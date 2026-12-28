# Use your own models

The catalog has hundreds of models. For one that it does not have, or that you trained yourself,
convert it once on your computer with **CavChat**, our desktop app, and give the result to the
plugin.

**Check the model's licence first.** Converting it does not change it: it says whether you may use
the model in your game and whether you may ship it, and what notices the game must carry.

## 1. Convert it

1. Install [CavChat](https://github.com/Bit-Lake-Lab/cavchat/releases) 0.1.3 or later (macOS,
   Windows or Linux).
2. Open **Tools > Model converter**.
3. Choose the model. It takes:
   - a folder downloaded from Hugging Face, or an MLX one;
   - a GGUF file;
   - a folder with a PyTorch checkpoint;
   - nanoGPT's `ckpt.pt`, or a llama2.c `.bin`.
4. Give it a **name**, for instance `my-npc`. It is the name the game will use.
5. Choose the **precision**. *4-bit (Q4_K_M)* is the usual one for a game: about a quarter of the
   size of 16-bit. *8-bit (Q8_0)* stays closer to the original. *Same as the original* changes
   nothing, and is the one for a GGUF that is already quantized.
6. Choose where in **Save to**. It starts as `Documents/CavChat/Converted`. Use a folder for each
   game: all the models of a folder ship together.
7. Convert.

The result is in the CAV format: a CAVS DB repository, which is a folder with `superblock.json`,
`metadata.sqlite` and `store/`. If the folder you chose had other files, it is inside, in
`CAVS DB models`. Do not rename or remove what is in it. One repository holds several models, and
keeps what they share once.

## 2. Try it in the editor

In **Project Settings > Plugins > CAV Runtime**, under *Advanced*, set **Source** to the absolute
path of that folder (the one with `superblock.json`), and use the name you gave the model:

```cpp
Cav->EnsureModel(TEXT("my-npc"), FCavEnsureOptions(), FCavOnReady::CreateUObject(this, &AMyNpc::OnReady));
```

The folder must exist and allow writing each time, even when the model has been loaded before:

| Error | Why |
|---|---|
| `MESH-E-NOT-FOUND` | *Source* is not the folder, or the name is another |
| `MESH-E-CAVS`, "attempt to write a readonly database" | the folder does not allow writing |

You can move the folder, if you change *Source* with it. The catalog's models still work beside it.

*Source* is for your computer. Clear it before you package the game: players do not have that
folder, and it turns the bundled models off.

## 3. Ship it with the game

From the plugin's folder:

```sh
python3 scripts/bundle-model.py --converted ~/Documents/CavChat/Converted --out MyGame/Content/CavModels
```

Every model in the folder ships, under its name. Your folder is not changed. To ship models of the
catalog too, name them:

```sh
python3 scripts/bundle-model.py tev1-0.8b --converted ~/Documents/CavChat/Converted --out MyGame/Content/CavModels
```

That one uses the `cavs-mesh` program that comes inside CavChat. On macOS the script finds it; on
Windows and Linux, give its path with `--converter` (it is in `app/resources`, where CavChat is
installed). It works for models of one GGUF file, not for one with a separate vision part.

Then, as for any bundled model:

1. **Plugins > CAV Runtime > Bundled Models Directory** = `CavModels`, and *Source* empty.
2. **Packaging > Additional Non-Asset Directories To Copy**: add `CavModels`.
3. Put the licence of each converted model in the game: the script only writes those of the catalog.

The plugin copies the models to a folder of the player's that can be written, so the game itself
can be installed where it cannot. The models take their size twice on disk, and some more once they
have been loaded.

## Which model decides

A converted chat model answers `Decide` as well as chats, but a small one decides badly (see the
[README](../README.md#use)). To decide, use the catalog's `tev1-0.8b`.

The converter in CavChat 0.1.3 is older than the newest decision models: it does not convert Clef,
GLiClass, GLiNER2 or NanoJev.

## What has been tested

GGUF files of SmolLM2 135M (4-bit and 8-bit), converted with the program inside CavChat 0.1.3, then
bundled with `bundle-model.py`, alone and with a catalog model. The plugin's engine-free core loaded
them, chatted and decided with no network and without the original folder, on macOS and Linux. Other
formats and models depend on the converter, and nothing of this has been tried in a game packaged
by Unreal.
