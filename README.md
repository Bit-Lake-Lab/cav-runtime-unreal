# CAV Runtime for Unreal Engine

AI models inside your game, on the player's own machine: characters that talk, typed decisions,
embeddings, speech to text and text to speech. No server computes an answer.

Written for Unreal Engine 5.4 or later, in C++ and Blueprint. **It has not been built with Unreal
yet**: see [what has been tested](#platforms).

## Install

Download the plugin from the [releases](https://github.com/Bit-Lake-Lab/cav-runtime-unreal/releases), put
its `CavRuntime` folder in your project's `Plugins` folder and open the project. It ships as
source, so the project needs a C++ toolchain; a Blueprint-only project gets one by adding any C++
class.

This repository does not have the native libraries. In a copy of it, run
`python3 scripts/fetch-natives.py` first.

## Use

Add `"CavRuntime"` to your module's `PrivateDependencyModuleNames`, then:

```cpp
#include "CavRuntimeSubsystem.h"

void AMyNpc::BeginPlay()
{
	Super::BeginPlay();
	Cav = GetGameInstance()->GetSubsystem<UCavRuntimeSubsystem>();   // downloads the model the first time
	Cav->EnsureModel(TEXT("smollm-135m"), FCavEnsureOptions(), FCavOnReady::CreateWeakLambda(this, [this](const FCavReadyModel&, const FCavError& Error)
	{
		if (Error.IsError()) { UE_LOG(LogTemp, Warning, TEXT("%s"), *Error.Message); return; }
		FCavChatRequest Request;
		Request.Messages.Emplace(TEXT("user"), TEXT("Hello!"));
		Cav->Chat(TEXT("smollm-135m"), Request, FCavOnChat(), FCavOnText::CreateWeakLambda(this, [this](const FString& Piece) { Speech += Piece; }));
	}));
}
```

Every method returns at once and calls its delegates on the game thread; the last one is called
exactly once. `Cancel` takes the handle that a call returns. Ending the game cancels everything
without waiting.

In Blueprint, the nodes under **CAV Runtime** do the same: *Ensure Model*, *Chat (Streaming)*,
*Decide*, *Embed Texts*, *Transcribe Speech*, *Speak Text*, *List Installed Models*, *List Catalog
Models*, *Unload Model*, *Remove Model*, *Reset Chat Session* and *Call CAV Runtime (JSON)*. Each
has a pin for the result and one for the error, and its *Async Action* pin has *Cancel*.

`Decide` answers typed questions about a situation, and can only choose among your options:

```cpp
FCavDecideRequest Request;
Request.State = TEXT("The player draws a sword in the shop.");
FCavQuestion& Question = Request.Questions.AddDefaulted_GetRef();
Question.Id = TEXT("action");
Question.Options = {FCavOption(TEXT("trade")), FCavOption(TEXT("attack")), FCavOption(TEXT("flee"))};
Cav->Decide(Model, Request, FCavOnDecided::CreateUObject(this, &AMyNpc::OnDecided));   // Response.Find("action")->Choice
```

Each option gets a probability and no text is written. Entities and
several options at once take a model made for them.

Decide with `tev1-0.8b`, the catalog's model made to decide (834 MB, Apache-2.0). Chat models
answer too, but a small one is no judge: in our trials `smollm-135m` chose the first option
whatever the situation was, and said it was 95 % sure. Try your own questions, with the options in
several orders, and look at the confidence before you act on an answer.

## Example

[Examples/NpcDemo](Examples/NpcDemo) is a blacksmith who answers as the model writes and decides
what to do. Open `NpcDemo.uproject`, press Play, and talk to him with the keys 1, 2 and 3. It has
no assets: the character is `TalkingNpc.cpp`. `ChatModel` and `DecideModel` are properties of
his: he talks with `smollm-135m`, the smallest, and decides with `tev1-0.8b`, so the first run
downloads about 0.9 GB.

## Models

**Project Settings > Plugins > CAV Runtime** has the catalog, the folder of models that ship with
the game, and how many calls run at once. A model comes from one of these:

- **The catalog** (the default): the player downloads it, once, with `EnsureModel`.
- **The game itself**, with no network:
  1. `python3 scripts/bundle-model.py smollm-135m --out MyGame/Content/CavModels`
  2. Set *Bundled Models Directory* to `CavModels`.
  3. Add `CavModels` to *Packaging > Additional Non-Asset Directories To Copy*.

  With `--converted FOLDER` it takes models of your own too.

  The plugin copies the models to the player's folder the first time, so they take their size
  twice on disk.
- **A CAVS DB repository** of yours, in *Source*: a URL or a folder. It replaces the bundled models.

**[Use your own models](docs/converted-models.md)**: convert one from Hugging Face, MLX, PyTorch or
GGUF with the CavChat app, try it in the editor and ship it with the game.

Models live in `Saved/CavRuntime`, or the game's folder for downloads on Android and iOS. Only one
process can use the folder at a time: a second copy of the game on the same machine gets an error.
Clients of one editor share it.

Each model has its publisher's licence. Check that it lets you use it, and redistribute it if you
ship it.

## Platforms

| Platform | Engine-free core | Unreal layer |
|---|---|---|
| macOS arm64 (13+) | tested with the real runtime | not built with Unreal |
| Linux x64 and arm64 (glibc 2.28+) | tested with the real runtime, in containers | not built with Unreal |
| Windows x64 | tested by the CI with the real runtime | not built with Unreal |
| Android arm64 (API 26+) | compiled, not run | not built with Unreal |
| iOS arm64 (15+) | tested on the simulator; for devices, compiled and linked, not run | not built with Unreal |

Unreal may ask for a newer system than the runtime does. There is no library for Intel Macs, for
the iOS simulator or for consoles: on an Intel Mac, calls end with an error.

The library is about 45 MB on macOS and Linux and 80 MB on Windows. It is opened by its path when
the game first makes a call, not linked, so there is no import library, delay-load or rpath to set
up, and a missing library is an error rather than a game that does not start. On iOS it is linked.

## Building and testing

What needs no engine:

```sh
python3 scripts/fetch-natives.py --platform Mac
cmake -S tests/core -B tests/build -DCAV_LIBRARY="$PWD/Source/ThirdParty/CavRuntimeLibrary/lib/Mac/libmesh_ffi.dylib"
cmake --build tests/build && ctest --test-dir tests/build --output-on-failure
python3 tests/check_unreal.py
```

The last one compiles the Unreal layer against small stubs of ours. It finds typing mistakes; it is
**not** a build with UnrealBuildTool.

What needs Unreal, on macOS (`UE="/Users/Shared/Epic Games/UE_5.9/Engine"`), from this folder, with
every library fetched:

```sh
# 1. The plugin, as Fab builds it. Ends with BUILD SUCCESSFUL.
"$UE/Build/BatchFiles/RunUAT.sh" BuildPlugin -Plugin="$PWD/CavRuntime.uplugin" \
    -Package="$HOME/CavRuntime-5.9" -TargetPlatforms=Mac+IOS -Rocket -StrictIncludes

# 2. The demo, for the editor
"$UE/Build/BatchFiles/Mac/Build.sh" NpcDemoEditor Mac Development \
    -Project="$PWD/Examples/NpcDemo/NpcDemo.uproject" -WaitMutex

# 3. The automation tests; without -CavTestModel, the one that downloads 90 MB is left out
"$UE/Binaries/Mac/UnrealEditor-Cmd" "$PWD/Examples/NpcDemo/NpcDemo.uproject" \
    -ExecCmds="Automation RunTests CavRuntime; Quit" -unattended -nullrhi -nosplash -log \
    -CavTestModel=smollm-135m -ReportExportPath="$HOME/CavRuntime-tests"

# 4. A packaged game, to see that the library is in it: press 1 and he answers
"$UE/Build/BatchFiles/RunUAT.sh" BuildCookRun -project="$PWD/Examples/NpcDemo/NpcDemo.uproject" \
    -platform=Mac -clientconfig=Shipping -build -cook -stage -pak -archive -archivedirectory="$HOME/NpcDemo"
```

On Windows, in a command prompt:

```bat
set UE=C:\Program Files\Epic Games\UE_5.9\Engine
"%UE%\Build\BatchFiles\RunUAT.bat" BuildPlugin -Plugin="%CD%\CavRuntime.uplugin" -Package="C:\CavRuntime-5.9" -TargetPlatforms=Win64+Android -Rocket -StrictIncludes
"%UE%\Build\BatchFiles\Build.bat" NpcDemoEditor Win64 Development -Project="%CD%\Examples\NpcDemo\NpcDemo.uproject" -WaitMutex
"%UE%\Binaries\Win64\UnrealEditor-Cmd.exe" "%CD%\Examples\NpcDemo\NpcDemo.uproject" -ExecCmds="Automation RunTests CavRuntime; Quit" -unattended -nullrhi -nosplash -log -CavTestModel=smollm-135m -ReportExportPath="C:\CavRuntime-tests"
"%UE%\Build\BatchFiles\RunUAT.bat" BuildCookRun -project="%CD%\Examples\NpcDemo\NpcDemo.uproject" -platform=Win64 -clientconfig=Shipping -build -cook -stage -pak -archive -archivedirectory="C:\NpcDemo"
```

Add `Linux+LinuxArm64` on Windows with Epic's cross-compilation toolchain. Do step 1 with every
version of the engine you publish for.

`python3 scripts/package.py` makes the release archive, and `--engine 5.9` the one Fab asks for
that version of the engine.

## Limits

- `Transcribe` and `Speak` answer when they finish: no partial results.
- Cancelling a chat stops it at its next word. Other work already running ends in the background,
  and its result is dropped.
- A model's first use converts it on the player's machine, and takes memory about its size.
- The Mac App Store and notarization ask you to sign the library inside your game like the rest.

## Licence

The code is under the [Apache License 2.0](LICENSE). The CAV Runtime libraries have
[their own terms](LICENSE-BINARIES.md), and include the software listed, with its
licences, in [THIRD-PARTY-NOTICES.txt](Source/ThirdParty/CavRuntimeLibrary/THIRD-PARTY-NOTICES.txt):
your game must carry those notices too.
