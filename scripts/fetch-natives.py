#!/usr/bin/env python3
"""Bring the CAV Runtime library of each platform named in natives.json into the plugin
(Source/ThirdParty/CavRuntimeLibrary/lib), checked against its SHA-256.

    python3 scripts/fetch-natives.py                       # every platform
    python3 scripts/fetch-natives.py --platform Mac        # one (repeat for more)
    python3 scripts/fetch-natives.py --from DIR            # archives already downloaded
    python3 scripts/fetch-natives.py --use Mac=PATH        # a library built elsewhere, unchecked

The iOS library is static. It is linked into the game's executable, so its symbols other than
the C API (it carries SQLite and Zstandard, as other plugins may) are hidden here first. That
takes Xcode: on other systems the iOS library is skipped.
"""
import argparse
import hashlib
import json
import shutil
import subprocess
import sys
import tarfile
import tempfile
import urllib.request
import zipfile
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
LIBRARY = ROOT / "Source/ThirdParty/CavRuntimeLibrary"


def sha256(path: Path) -> str:
    h = hashlib.sha256()
    with path.open("rb") as f:
        for block in iter(lambda: f.read(1 << 20), b""):
            h.update(block)
    return h.hexdigest()


def take(archive: Path, member: str, out: Path) -> str:
    """Extract `member` (at the root or under one folder) to `out`, and the C header to include/;
    returns the archive's BUILT_FROM."""

    def pick(names, *wanted):
        for want in wanted:
            for n in names:
                if n.removeprefix("./") == want or n.split("/", 1)[-1] == want:
                    return n
        raise SystemExit(f"{archive.name} has no {wanted[0]}")

    def extract(names, reader):
        with reader(pick(names, member)) as src, out.open("wb") as dst:
            shutil.copyfileobj(src, dst)
        with reader(pick(names, "cavs_mesh.h", "include/cavs_mesh.h")) as src:
            (LIBRARY / "include/cavs_mesh.h").write_bytes(src.read())
        with reader(pick(names, "BUILT_FROM")) as src:
            return src.read().decode().strip()

    if archive.suffix == ".zip":
        with zipfile.ZipFile(archive) as z:
            return extract(z.namelist(), z.open)
    with tarfile.open(archive) as t:
        return extract(t.getnames(), t.extractfile)


def hide_ios_symbols(library: Path) -> None:
    def xcrun(*args: str) -> str:
        return subprocess.run(["xcrun", *args], check=True, capture_output=True, text=True).stdout

    sdk = xcrun("--sdk", "iphoneos", "--show-sdk-path").strip()
    sdk_version = xcrun("--sdk", "iphoneos", "--show-sdk-version").strip()
    listing = subprocess.run(["xcrun", "nm", "-gU", str(library)], capture_output=True, text=True).stdout
    api = sorted({line.split()[-1] for line in listing.splitlines() if " _cavs_mesh_" in line})
    if not api:
        raise SystemExit(f"{library} exports no cavs_mesh_ function")
    with tempfile.TemporaryDirectory(dir=library.parent) as tmp:
        exports, joined, stripped = (Path(tmp) / n for n in ("exports", "joined.o", "cav_runtime.o"))
        exports.write_text("\n".join(api) + "\n")
        roots = [a for name in api for a in ("-u", name)]
        xcrun("ld", "-r", "-arch", "arm64", "-platform_version", "ios", "15.0", sdk_version, "-syslibroot", sdk,
              *roots, "-exported_symbols_list", str(exports), "-o", str(joined), str(library))
        xcrun("strip", "-S", "-x", str(joined), "-o", str(stripped))
        library.unlink()
        xcrun("libtool", "-static", "-o", str(library), str(stripped))


def main() -> int:
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--platform", action="append", metavar="NAME")
    ap.add_argument("--from", dest="source", type=Path, metavar="DIR")
    ap.add_argument("--use", action="append", default=[], metavar="NAME=PATH")
    args = ap.parse_args()

    spec = json.loads((ROOT / "natives.json").read_text())
    given = dict(item.split("=", 1) for item in args.use)
    names = args.platform or list(given) or list(spec["platforms"])
    for name in {*names, *given} - set(spec["platforms"]):
        ap.error(f"natives.json has no platform {name}; it has {', '.join(spec['platforms'])}")

    for name in names:
        info = spec["platforms"][name]
        out = LIBRARY / "lib" / info["path"]
        if name == "IOS" and (sys.platform != "darwin" or not shutil.which("xcrun")):
            print("IOS: skipped, it takes a Mac with Xcode")
            continue
        out.parent.mkdir(parents=True, exist_ok=True)
        if name in given:
            shutil.copy2(given[name], out)
            print(f"{name}: {given[name]} (not checked)")
        else:
            with tempfile.TemporaryDirectory() as tmp:
                archive = (args.source or Path(tmp)) / info["url"].rsplit("/", 1)[1]
                if not args.source:
                    print(f"{name}: downloading {archive.name}")
                    with urllib.request.urlopen(info["url"]) as r, archive.open("wb") as f:
                        shutil.copyfileobj(r, f)
                got = sha256(archive)
                if got != info["sha256"]:
                    print(f"{archive.name}: SHA-256 {got}, natives.json pins {info['sha256']}", file=sys.stderr)
                    return 1
                built = take(archive, info["member"], out)
            if built != spec["built_from"]:
                out.unlink()
                print(f"{archive.name}: built from {built}, natives.json says {spec['built_from']}", file=sys.stderr)
                return 1
        if name == "IOS":
            hide_ios_symbols(out)
        out.chmod(0o644 if out.suffix in (".a", ".dll") else 0o755)
        print(f"{name}: {out.relative_to(ROOT)} ({out.stat().st_size / (1 << 20):.0f} MB)")
    return 0


if __name__ == "__main__":
    sys.exit(main())
