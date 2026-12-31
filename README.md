# Top 1 Generator

Geode editor mod prototype for Geometry Dash.

## Included in this build

- An editor button named **Create a Top 1**, placed in the upper-right safe margin.
- A generation overlay with a live progress bar and percentage.
- Generation is performed in small batches across frames to avoid freezing the editor in one long synchronous loop.
- The generator uses the selected song's BPM when Geometry Dash exposes it.
- If the level already contains objects, generation continues after the current last object; otherwise it starts a new layout after the spawn.
- The first gameplay pass uses vanilla Geometry Dash blocks and spikes. Decoration is intentionally out of scope.

## Current limitations (important)

The editor bindings expose BPM and song offset, but do not expose a portable audio-duration value for every custom song. This version therefore uses a documented 180-second fallback when calculating its generation length. It is **not yet exact full-song duration synchronization**. The beat placement uses the editor's time-to-position mapping where available, with a BPM-based horizontal fallback.

This is an early gameplay generator prototype. It does not claim that generated layouts are verified Top 1 difficulty or guaranteed human-playable. The patterns and difficulty ramp need in-game testing and further development. No build should be described as a finished Top 1 generator until song duration, gameplay transitions, and playability have been validated.

## Build

GitHub Actions builds Geode packages for Android64 and Win64 and uploads successful packages as workflow artifacts.
