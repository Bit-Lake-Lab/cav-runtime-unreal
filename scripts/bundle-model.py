#!/usr/bin/env python3
"""Prepare models to ship inside a game, so that players download nothing.

    python3 scripts/bundle-model.py smollm-135m --out MyGame/Content/CavModels
    python3 scripts/bundle-model.py --converted ~/Documents/CavChat/Converted --out ...
    python3 scripts/bundle-model.py tev1-0.8b --converted ~/Documents/CavChat/Converted --out ...

Downloads each catalog model on this machine (macOS arm64, Linux or Windows x64), converts it as
the player's machine would, and writes a folder the plugin reads. In the project settings:

  Plugins > CAV Runtime > Bundled Models Directory = CavModels
  Packaging > Additional Non-Asset Directories To Copy = CavModels

--converted takes a folder where CavChat (Tools > Model converter) saved models: every model in it
ships, under the name you gave it. The folder is only read. Together with catalog models, it takes
the converter that comes inside CavChat: --converter says where, if the script does not find it.

A model's licence is its publisher's: check that it lets you redistribute the model. The script
writes the licence texts the catalog has beside the models; for a converted one, that is yours to do.
"""
import argparse
import ctypes
import hashlib
import json
import platform
import shutil
import subprocess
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


def repository(folder: Path) -> Path:
    """The CAVS DB repository in a folder CavChat saved to: the folder, or one it made inside."""
    for path in (folder, folder / "CAVS DB models"):
        if (path / "superblock.json").is_file() and (path / "metadata.sqlite").is_file():
            return path
    raise SystemExit(f"{folder} has no converted models: it is not a CAVS DB repository")


def default_converter() -> str | None:
    mac = Path("/Applications/CavChat.app/Contents/app/resources/cavs-mesh")
    return str(mac) if mac.is_file() else shutil.which("cavs-mesh")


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


def open_runtime(library: Path, data: Path, source: Path, catalog: str | None = None) -> Runtime:
    data.mkdir(parents=True, exist_ok=True)
    source.mkdir(parents=True, exist_ok=True)
    config = {"data_dir": str(data), "source": str(source)}
    return Runtime(library, {**config, "catalog": catalog} if catalog else config)


def add_converted(library: Path, converter: str, converted: Path, repo: Path, tmp: Path) -> None:
    """Store each model of one repository in another: its GGUF, as it is, by the converter."""
    data = tmp / "converted-data"
    rt = open_runtime(library, data, converted)
    models = rt.call("catalog")["models"]
    ready = {m["name"]: rt.call("ensure", m["name"])["manifest_id"] for m in models}
    rt.close()
    for name, manifest in ready.items():
        files = [p for v in (data / "cache/views/views").glob(f"{manifest}.*") for p in v.rglob("*.gguf")]
        if len(files) != 1:
            raise SystemExit(f"{name} is not a model of one GGUF file: ship it without catalog models")
        subprocess.run([converter, "import", str(files[0]), "--into", str(repo), "--name", name, "--type", "keep"], check=True)
    shutil.rmtree(data)


def main() -> int:
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("models", nargs="*", metavar="MODEL", help="catalog ids, for instance smollm-135m")
    ap.add_argument("--converted", type=Path, metavar="FOLDER", help="models converted with CavChat")
    ap.add_argument("--converter", default=default_converter(), metavar="PATH", help="CavChat's cavs-mesh program")
    ap.add_argument("--out", type=Path, required=True)
    ap.add_argument("--catalog", default=CATALOG)
    ap.add_argument("--library", type=Path)
    args = ap.parse_args()

    if not args.models and not args.converted:
        ap.error("name catalog models, or a folder with --converted")
    if args.models and args.converted and not args.converter:
        ap.error("catalog and converted models together take CavChat's cavs-mesh program: --converter PATH")
    if args.out.exists() and any(args.out.iterdir()) and not (args.out / "bundle.json").exists():
        ap.error(f"{args.out} is not empty and is not a bundle")
    library = args.library or default_library()
    if not library.exists():
        ap.error(f"{library} is missing: run scripts/fetch-natives.py first")

    out: Path = args.out.resolve()
    out.parent.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(dir=out.parent, prefix=".cav-bundle-") as tmp:
        stage = Path(tmp) / "bundle"
        stage.mkdir()
        # The runtime writes to a repository it opens, so the folder given is copied first.
        converted = Path(tmp) / "converted"
        if args.converted:
            shutil.copytree(repository(args.converted.expanduser().resolve()), converted)
        licences = {}
        if args.models:
            data = Path(tmp) / "data"
            rt = open_runtime(library, data, data / "source", args.catalog)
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
            refs = {m["id"]: m["ref"] for m in rt.call("installed")["models"] if "id" in m}
            refs = {m: refs[m] for m in args.models}
            licences = {m: rt.call("license", m).get("text") for m in args.models}
            rt.close()
            shutil.copytree(data / "cache" / "repo", stage / "repo")
            shutil.copytree(data / "cache" / "tensors", stage / "tensors")
            if args.converted:
                add_converted(library, args.converter, converted, stage / "repo", Path(tmp))
        else:
            refs = {}
            converted.rename(stage / "repo")

        # What the game will find, asked of the repository itself.
        rt = open_runtime(library, Path(tmp) / "check", stage / "repo")
        shipped = {m["name"]: f"{m['name']}@{m['version']}" for m in rt.call("catalog")["models"]}
        for name, ref in shipped.items():
            if ref not in refs.values():
                if name in refs:
                    raise SystemExit(f"{name} is the name of a converted model and of a catalog one: convert it with another")
                refs[name] = ref
        rt.close()
        if not refs:
            raise SystemExit("there is no model to ship")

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
            "models": [{"id": m, "ref": ref} for m, ref in refs.items()],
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
    print(f"{out}: {', '.join(refs)}, {len(files)} files, {total / (1 << 20):.0f} MB")
    return 0


if __name__ == "__main__":
    sys.exit(main())
