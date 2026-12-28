#!/usr/bin/env python3
"""Prepare models to ship inside a game, so that players download nothing.

    python3 scripts/bundle-model.py smollm-135m --out MyGame/Content/CavModels

Downloads each catalog model on this machine (macOS arm64, Linux or Windows x64), converts it as
the player's machine would, and writes a folder the plugin reads. In the project settings:

  Plugins > CAV Runtime > Bundled Models Directory = CavModels
  Packaging > Additional Non-Asset Directories To Copy = CavModels

A model's licence is its publisher's: check that it lets you redistribute the model. The script
writes the licence texts the catalog has beside the models.
"""
import argparse
import ctypes
import hashlib
import json
import platform
import shutil
import sys
import tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
CATALOG = "https://cavchat-api.bitlakelab.com/v1/models/catalog"


def default_library() -> Path:
    machine = platform.machine().lower()
    folder = {
        ("darwin", "arm64"): "Mac/libmesh_ffi.dylib",
        ("win32", "amd64"): "Win64/mesh_ffi.dll",
        ("linux", "x86_64"): "Linux/libmesh_ffi.so",
        ("linux", "aarch64"): "LinuxArm64/libmesh_ffi.so",
    }.get((sys.platform, machine))
    if not folder:
        raise SystemExit(f"there is no runtime library for {sys.platform} {machine}")
    return ROOT / "Source/ThirdParty/CavRuntimeLibrary/lib" / folder


class Runtime:
    def __init__(self, library: Path, config: dict):
        self.c = ctypes.CDLL(str(library))
        self.c.cavs_mesh_free_string.argtypes = [ctypes.c_void_p]
        self.c.cavs_mesh_close.argtypes = [ctypes.c_void_p]
        self.handle = None
        self.handle = self.call("open", json.dumps(config), raw=True)

    def call(self, name: str, *args, raw: bool = False):
        fn = getattr(self.c, "cavs_mesh_" + name)
        fn.restype = ctypes.c_void_p
        err = ctypes.c_void_p()
        handle = [] if self.handle is None else [ctypes.c_void_p(self.handle)]
        result = fn(*handle, *[a.encode() if isinstance(a, str) else a for a in args], ctypes.byref(err))
        if not result:
            text = ctypes.string_at(err).decode() if err.value else "{}"
            error = json.loads(text).get("error", {})
            raise SystemExit(f"{error.get('code', name)}: {error.get('message', text)}")
        if raw:
            return result
        text = ctypes.string_at(result).decode()
        self.c.cavs_mesh_free_string(result)
        return json.loads(text)

    def close(self) -> None:
        self.c.cavs_mesh_close(self.handle)


def main() -> int:
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("models", nargs="+", metavar="MODEL", help="catalog ids, for instance smollm-135m")
    ap.add_argument("--out", type=Path, required=True)
    ap.add_argument("--catalog", default=CATALOG)
    ap.add_argument("--library", type=Path)
    args = ap.parse_args()

    if args.out.exists() and any(args.out.iterdir()) and not (args.out / "bundle.json").exists():
        ap.error(f"{args.out} is not empty and is not a bundle")
    library = args.library or default_library()
    if not library.exists():
        ap.error(f"{library} is missing: run scripts/fetch-natives.py first")

    out: Path = args.out.resolve()
    out.parent.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(dir=out.parent, prefix=".cav-bundle-") as tmp:
        data = Path(tmp) / "data"
        (data / "source").mkdir(parents=True)
        rt = Runtime(library, {"data_dir": str(data), "source": str(data / "source"), "catalog": args.catalog})
        step = ctypes.CFUNCTYPE(ctypes.c_int, ctypes.c_char_p, ctypes.c_void_p)
        seen = []

        def show(event, _user):
            e = json.loads(event)
            if (e["model"], e["phase"]) not in seen:
                seen.append((e["model"], e["phase"]))
                print(f"{e['model']}: {e['phase']}")
            return 1

        callback = step(show)
        for model in args.models:
            rt.call("ensure_progress", model, "{}", callback, None)
        installed = {m["id"]: m["ref"] for m in rt.call("installed")["models"] if "id" in m}
        licences = {m: rt.call("license", m).get("text") for m in args.models}
        rt.close()

        stage = Path(tmp) / "bundle"
        stage.mkdir()
        shutil.copytree(data / "cache" / "repo", stage / "repo")
        shutil.copytree(data / "cache" / "tensors", stage / "tensors")
        files = []
        digest = hashlib.sha256()
        for path in sorted(p for p in stage.rglob("*") if p.is_file()):
            relative = path.relative_to(stage).as_posix()
            files.append({"path": relative, "bytes": path.stat().st_size})
            digest.update(f"{relative}\0{path.stat().st_size}\0".encode())
            digest.update(hashlib.sha256(path.read_bytes()).digest())
        manifest = {
            "format": 1,
            "id": digest.hexdigest()[:16],
            "source": "repo",
            "models": [{"id": m, "ref": installed[m]} for m in args.models],
            "files": files,
        }
        (stage / "bundle.json").write_text(json.dumps(manifest, indent=1) + "\n")
        for model, text in licences.items():
            if text:
                (stage / f"LICENSE-{model}.txt").write_text(text, encoding="utf-8")
        if out.exists():
            shutil.rmtree(out)
        stage.rename(out)
    total = sum(f["bytes"] for f in files)
    print(f"{out}: {', '.join(args.models)}, {len(files)} files, {total / (1 << 20):.0f} MB")
    return 0


if __name__ == "__main__":
    sys.exit(main())
