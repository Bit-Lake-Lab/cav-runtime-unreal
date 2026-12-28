#!/usr/bin/env python3
"""Make the plugin's release archives, with the libraries inside, in dist/.

    python3 scripts/fetch-natives.py
    python3 scripts/package.py                              # CavRuntime-<version>.zip, for GitHub
    python3 scripts/package.py --engine 5.8 --engine 5.9    # one for each engine version, for Fab

Fab asks for one archive for each version of the engine, with that version in the .uplugin.
Writes SHA256SUMS beside them.
"""
import argparse
import hashlib
import json
import re
import zipfile
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
LIBRARY = "Source/ThirdParty/CavRuntimeLibrary"
FILES = ["README.md", "CHANGELOG.md", "LICENSE", "LICENSE-BINARIES.md", "NOTICE", "natives.json", "scripts/bundle-model.py"]
FOLDERS = ["Config", "docs", "Resources", "Source"]
WHEN = (2026, 1, 1, 0, 0, 0)  # the same files make the same archive


def plugin_files() -> list[Path]:
    files = [ROOT / name for name in FILES]
    for folder in FOLDERS:
        files += [p for p in (ROOT / folder).rglob("*") if p.is_file() and p.name not in (".DS_Store", "fetched.json")]
    return sorted(files)


def main() -> int:
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--engine", action="append", default=[], metavar="5.X")
    ap.add_argument("--out", type=Path, default=ROOT / "dist")
    args = ap.parse_args()
    for engine in args.engine:
        if not re.fullmatch(r"5\.\d+", engine):
            ap.error(f"--engine takes a version such as 5.9, not {engine}")

    natives = json.loads((ROOT / "natives.json").read_text())
    record = ROOT / LIBRARY / "lib/fetched.json"
    fetched = json.loads(record.read_text()) if record.exists() else {}
    for name, info in natives["platforms"].items():
        library = ROOT / LIBRARY / "lib" / info["path"]
        if not library.is_file() or fetched.get(name) != [natives["built_from"], hashlib.sha256(library.read_bytes()).hexdigest()]:
            raise SystemExit(f"{name}: lib/ does not have the library natives.json names; run scripts/fetch-natives.py (iOS takes a Mac)")

    descriptor = json.loads((ROOT / "CavRuntime.uplugin").read_text())
    args.out.mkdir(parents=True, exist_ok=True)
    sums = []
    for engine in args.engine or [None]:
        stamped = dict(descriptor)
        if engine:
            stamped["EngineVersion"] = f"{engine}.0"
        archive = args.out / f"CavRuntime-{descriptor['VersionName']}{f'-ue{engine}' if engine else ''}.zip"
        with zipfile.ZipFile(archive, "w", zipfile.ZIP_DEFLATED) as z:

            def add(name: str, data: bytes) -> None:
                info = zipfile.ZipInfo(f"CavRuntime/{name}", WHEN)
                info.compress_type = zipfile.ZIP_DEFLATED
                info.external_attr = (0o755 if name.endswith((".so", ".dylib", ".py")) else 0o644) << 16
                z.writestr(info, data)

            add("CavRuntime.uplugin", (json.dumps(stamped, indent="\t") + "\n").encode())
            for path in plugin_files():
                add(path.relative_to(ROOT).as_posix(), path.read_bytes())
        digest = hashlib.sha256(archive.read_bytes()).hexdigest()
        sums.append(f"{digest}  {archive.name}\n")
        print(f"{archive} ({archive.stat().st_size / (1 << 20):.0f} MB) {digest}")
    (args.out / "SHA256SUMS").write_text("".join(sums))
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
