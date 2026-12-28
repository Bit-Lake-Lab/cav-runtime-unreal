# CAV Runtime binaries

> **DRAFT — terms to be confirmed by Bit Lake Lab (legal review).** Nothing in this file is
> final. Until it is, ask Bit Lake Lab before you redistribute the binaries in any way not
> described below.

The source code in this repository is licensed under the Apache License 2.0 ([LICENSE](LICENSE)).
That licence does **not** cover the prebuilt CAV Runtime binaries, which are not in the repository:
`scripts/fetch-natives.py` brings them, and a release of the plugin carries them in
`Source/ThirdParty/CavRuntimeLibrary/lib`.

| file | platform |
|---|---|
| `Mac/libmesh_ffi.dylib` | macOS arm64 |
| `Win64/mesh_ffi.dll` | Windows x86-64 |
| `Linux/libmesh_ffi.so`, `LinuxArm64/libmesh_ffi.so` | Linux x86-64 and arm64 |
| `Android/arm64-v8a/libmesh_ffi.so` | Android arm64 |
| `IOS/libmesh_ffi.a` | iOS arm64 |

The runtime is proprietary software of Bit Lake Lab. It is distributed in binary form only; its
source code is not published.

You may use the binaries, and redistribute them unmodified inside games and applications you build
with this plugin.

The C header `cavs_mesh.h` describes the runtime's interface so that this plugin, and your own
code, can call it.

The third-party software inside them, and its licences, are in
[THIRD-PARTY-NOTICES.txt](Source/ThirdParty/CavRuntimeLibrary/THIRD-PARTY-NOTICES.txt).

The full terms will be written after that review.
