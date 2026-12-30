# Changelog

## 0.1.2 - 2026-12-30

- CAV Runtime 0.13.0, from 0.10.0:
  - Several characters can think and answer at once: calls to one model are answered together, as many as the plugin's settings let run at once.
    Before, the second waited for the first to end. Together they usually finish sooner, and each one is slower than
    alone.
  - A long prompt no longer stops the answers already under way.
  - Removing a model gives back all of its disk space.
  - A data folder closed and opened again at once is no longer refused as in use.
- Models installed by earlier versions stay installed.

The plugin has still not been built with Unreal Engine.

## 0.1.1 - 2026-12-28

- The repository is now `cav-runtime-unreal`. The plugin is still `CavRuntime`.
- `scripts/bundle-model.py --converted` ships models converted with CavChat, alone or with the catalog's. The new guide
  is in `docs/converted-models.md`.
- The terms of the CAV Runtime libraries are final. The libraries are the same, of CAV Runtime 0.10.0.

The plugin has still not been built with Unreal Engine.

## 0.1.0 - 2026-12-28

First version, with CAV Runtime 0.10.0. It has not been built with Unreal Engine yet.

- `UCavRuntimeSubsystem`: ensure (with progress), chat (streaming, sessions, tools), `Decide`, embeddings, speech to
  text, text to speech, list, unload and remove models, and any call as JSON. Every call can be cancelled.
- A Blueprint node for each.
- Models that ship with the game, prepared with `scripts/bundle-model.py`.
- `Examples/NpcDemo`: a character who talks and decides what to do.
