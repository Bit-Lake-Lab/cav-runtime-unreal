# Changelog

## 0.1.0 - 2026-12-28

First version, with CAV Runtime 0.10.0. It has not been built with Unreal Engine yet.

- `UCavRuntimeSubsystem`: ensure (with progress), chat (streaming, sessions, tools), `Decide`, embeddings, speech to
  text, text to speech, list, unload and remove models, and any call as JSON. Every call can be cancelled.
- A Blueprint node for each.
- Models that ship with the game, prepared with `scripts/bundle-model.py`.
- `Examples/NpcDemo`: a character who talks and decides what to do.
