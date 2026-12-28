#!/usr/bin/env python3
"""What can be checked of the Unreal layer without Unreal.

    python3 tests/check_unreal.py [--cxx clang++]

- Compiles every .cpp of the plugin and of the demo, for each platform's branches, against
  tests/ue_stubs, with the warnings Unreal turns into errors. This is not a build with
  UnrealBuildTool: see tests/ue_stubs/UnrealStubs.h.
- Checks what Fab asks of a code plugin, and what UnrealHeaderTool asks of headers.
"""
import argparse
import json
import re
import subprocess
import sys
import tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
PLUGIN = ROOT / "Source/CavRuntime"
DEMO = ROOT / "Examples/NpcDemo/Source/NpcDemo"
PLATFORMS = ("WINDOWS", "MAC", "LINUX", "ANDROID", "IOS")
problems: list[str] = []


def problem(text: str) -> None:
    problems.append(text)


def check_files() -> None:
    names = subprocess.run(["git", "ls-files", "-co", "--exclude-standard"], cwd=ROOT, capture_output=True, text=True, check=True)
    for name in names.stdout.splitlines():
        path = ROOT / name
        # Fab: 170 characters for a path, from the plugin's folder.
        if len("CavRuntime/" + name) > 170:
            problem(f"{name}: the path is longer than 170 characters")
        if path.suffix in (".h", ".cpp", ".cs") and "ThirdParty/CavRuntimeLibrary/include" not in name:
            if not path.read_text().startswith("// Copyright (c) 2026 Bit Lake Lab LLC."):
                problem(f"{name}: no copyright line")

    descriptor = json.loads((ROOT / "CavRuntime.uplugin").read_text())
    for module in descriptor["Modules"]:
        if not module.get("PlatformAllowList"):
            problem(f"CavRuntime.uplugin: {module['Name']} has no PlatformAllowList")
    if not re.search(rf"^## \[?{re.escape(descriptor['VersionName'])}\]?", (ROOT / "CHANGELOG.md").read_text(), re.M):
        problem(f"CHANGELOG.md does not have {descriptor['VersionName']}")


def check_headers() -> None:
    headers = [*PLUGIN.glob("Public/*.h"), *DEMO.glob("*.h")]
    delegates = {}
    for header in headers:
        for name in re.findall(r"^DECLARE_DYNAMIC_MULTICAST_DELEGATE_\w+\((\w+)", header.read_text(), re.M):
            delegates[name] = header
    for header in headers:
        text = header.read_text()
        where = header.relative_to(ROOT)
        includes = re.findall(r'^#include "(.+)"', text, re.M)
        if re.search(r"^(UCLASS|USTRUCT|UENUM)\(", text, re.M) and includes[-1] != f"{header.stem}.generated.h":
            problem(f"{where}: {header.stem}.generated.h must be the last include")
        if "Core/CavCore" in text or "std::" in text:
            problem(f"{where}: a public header shows the core")
        reflected = len(re.findall(r"^(UCLASS|USTRUCT)\(", text, re.M))
        if reflected != text.count("GENERATED_BODY()"):
            problem(f"{where}: {reflected} reflected types and {text.count('GENERATED_BODY()')} GENERATED_BODY()")
        for body in re.split(r"^UCLASS\(", text, flags=re.M)[1:]:
            kind = re.search(r"^class \w+ (\w+)", body, re.M)
            pins = re.findall(r"UPROPERTY\(BlueprintAssignable\)\s+(\w+) \w+;", body)
            if len(set(pins)) > 1:
                problem(f"{where}: {kind[1]} mixes delegate types {sorted(set(pins))}: its node would lose pins")
            for pin in pins:
                if pin not in delegates:
                    problem(f"{where}: {kind[1]} uses {pin}, which is not a dynamic multicast delegate")


def compile_all(cxx: str) -> int:
    count = 0
    with tempfile.TemporaryDirectory() as tmp:
        forward = Path(tmp)
        sources = [*PLUGIN.rglob("*.cpp"), *DEMO.glob("*.cpp")]
        ours = {p.name for p in ROOT.rglob("Source/**/*.h")}
        for path in [*sources, *PLUGIN.rglob("*.h"), *DEMO.glob("*.h")]:
            for include in re.findall(r'^#include "(.+)"', path.read_text(), re.M):
                if Path(include).name not in ours:
                    target = forward / include
                    target.parent.mkdir(parents=True, exist_ok=True)
                    target.write_text("" if include.endswith(".generated.h") else '#include "UnrealStubs.h"\n')
        for platform in PLATFORMS:
            defines = [f"-DPLATFORM_{p}={int(p == platform)}" for p in PLATFORMS]
            for arm in (0, 1) if platform == "LINUX" else (0,):
                for source in sources:
                    if "Core" in source.parts:
                        continue  # the core is built for real by tests/core
                    # GENERATED_BODY gives each class its Super; here a base's comes from its text.
                    result = subprocess.run(
                        [cxx, "-std=c++20", "-fsyntax-only", "-fno-exceptions", "-fno-rtti", "-Wall", "-Wextra", "-Wshadow",
                         "-Wundef", "-Wno-unused-parameter", "-Werror", "-DCAV_IN_UNREAL=1",
                         f"-DCAV_STATIC_RUNTIME={int(platform == 'IOS')}", f"-DPLATFORM_CPU_ARM_FAMILY={arm}", *defines,
                         f"-I{forward}", f"-I{ROOT / 'tests/ue_stubs'}", f"-I{PLUGIN / 'Public'}", f"-I{PLUGIN / 'Private'}",
                         f"-I{DEMO}", "-include", "UnrealStubs.h", str(with_super(source, forward))],
                        capture_output=True, text=True)
                    count += 1
                    if result.returncode:
                        problem(f"{source.relative_to(ROOT)} ({platform}):\n{result.stderr[:3000]}")
    return count


def with_super(source: Path, folder: Path) -> Path:
    """The source, with Super written out: UnrealHeaderTool gives it to each class."""
    text = source.read_text()

    def base(match: re.Match) -> str:
        owner = re.findall(r"^\w[\w\s*&]*?(\w+)::~?\w+\(", text[: match.start()], re.M)[-1]
        for header in [*PLUGIN.glob("Public/*.h"), *DEMO.glob("*.h")]:
            found = re.search(rf"class (?:CAVRUNTIME_API )?{owner} : public (\w+)", header.read_text())
            if found:
                return found[1] + "::"
        raise SystemExit(f"{source}: no base for {owner}")

    out = folder / "sources" / source.name
    out.parent.mkdir(exist_ok=True)
    out.write_text(f'#line 1 "{source}"\n' + re.sub(r"\bSuper::", base, text))
    return out


def main() -> int:
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--cxx", default="clang++")
    args = ap.parse_args()
    check_files()
    check_headers()
    compiled = compile_all(args.cxx)
    for text in problems:
        print(text)
    print(f"{compiled} compilations against stubs, {len(problems)} problems")
    return 1 if problems else 0


if __name__ == "__main__":
    sys.exit(main())
