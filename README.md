# Top 1 Generator

A Geode mod prototype for Geometry Dash. The first milestone adds a dedicated **Create a Top 1** button to the editor and generates a deterministic, high-difficulty vanilla-object layout.

## Current prototype scope

- Editor-only button with a dedicated menu node ID.
- No decoration system.
- Uses original Geometry Dash object IDs only.
- Deterministic pattern grammar with a difficulty ramp.
- Android 64-bit build target for modern Android tablets.

## Important status

This is an early prototype, not a verified Demonlist Top 1 generator. The current generator uses a fixed-length pattern pass; it does **not yet** read the selected song's duration or perform beat/onset analysis. Those are the next engineering milestones. A level can only be called genuinely music-synchronized after its object timings have been derived from the song's actual audio data and playtested.

## Build

The GitHub Actions workflow builds the Android64 package and uploads the `.geode` file as an artifact. Open the Actions run, then download the artifact from its Artifacts section.
