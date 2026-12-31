# Top 1 Generator

A Geode editor mod for generating a full-length, high-difficulty Geometry Dash gameplay layout.

## Generator

- **Create a Top 1** button in the editor, positioned away from the standard lower toolbars.
- Generates the complete layout after one press, in small batches so the editor can continue rendering.
- Reads the selected song duration from Geometry Dash's audio engine and uses the selected song BPM.
- Uses Geometry Dash's editor time-to-position mapping so speed changes and song offset affect placement.
- Can generate in an empty level or extend an existing level after its last object.
- Uses original Geometry Dash blocks and spikes. Decoration is intentionally left to the creator.
- Displays generation progress and finishes with **Top 1 generated!**.

## Gameplay engine

The generator uses deterministic gameplay phrases with floor, ceiling, split, platform and recovery beats. Density increases through the song instead of placing unrelated random objects. This is a first gameplay engine and requires in-game playtesting and tuning before any generated level can be called verified Top 1 or human-verified.

## Build

GitHub Actions builds Geode packages for Android64 and Win64 and uploads successful packages as workflow artifacts.
