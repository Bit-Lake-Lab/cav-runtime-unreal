# Changelog

## 0.1.0 - unreleased

First version, with CAV Runtime 0.9.22.

- `UCavRuntimeSubsystem`: ensure (with progress), chat (streaming, sessions, tools), `Decide`, embeddings, speech to
  text, text to speech, list, unload and remove models, and any call as JSON. Every call can be cancelled.
- A Blueprint node for each.
- Models that ship with the game, prepared with `scripts/bundle-model.py`.
- `Examples/NpcDemo`: a character who talks and decides what to do.

`Decide` needs CAV Runtime 0.10.0. With 0.9.22 it ends with an error that says so.
