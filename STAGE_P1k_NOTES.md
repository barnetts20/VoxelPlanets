# Stage P1k: the spawn's long frames, measured where they are; the climate snapshot on disk; the atmosphere configured before it generates

Owner, 2026-11-20 21:53 (through Unified Universe): "Spawn speed of planets needs to be improved alongside their impact on performance during their spawn spin up." The owner approved changes to VoxelPlanets for it (delivered uncommitted, on the working tree as it stood: 74 of the owner's own uncommitted changes, the caves work, untouched).

This stage changes VoxelPlanets only. CloudAtmosphere is unchanged (its `ActiveSimConfig` is read, not changed).

## What the logs showed (2026-11-20, three builds)
**After P1d and P1i the planet's own longest tick is 147-240 ms, and the spawn timeline's line looks fine. The frames are not.** The home planet's first build (disk-cached bake), in the log's own timestamps:

| Frame | Length | In it |
|---|---|---|
| the acquire | ~0.8 s (with PIE's start) | the noise sets read and their statistics |
| `Initialize` | ~1.2 s | the land surface cache (110 MB of atlases), the ocean's wave cascades and clipmap, the terrain's bricks set up; the ocean's rings set up |
| the next | ~0.7 s | the ocean's lakes set up |

The planet's tick in the Initialize frame was 217 ms; **the rest of each long frame is outside the planet's tick, where the timeline doesn't look.** A second planet built on approach (PlanetActor_1, 489,000 km out) showed the same: its frame after `Initialize` was ~0.73 s, 0.66 s of it in the ocean's first tick before its rings were made. Over the 12 s of the build the game ran at ~15 fps.

The chain to `Initialize` is also serial: the bake (1.4 s from the disk cache), the climate capture (the sim restarted, its spin-up and climate window: 2.0 s), the climate field, the ice shelf (1.3 s), the compositor with the cave bake (1.85 s). Only the bake was cached on disk.

## What changes
**1. The build's long frames, logged (measurement).** The timeline now notes each frame of a build in parts: the planet's tick, its ocean's tick, its terrain's tick and its land material (the end of the actors' tick), and the steps inside them: every `ESpent` scope, and the ocean's tick and surface update step by step (terrain bind, weather source, shore field, land cache, inputs, coast field, wave model and weather, cascades, flush/rewrites/probe, rings made, material, rings, wave frame, underwater, surface pass). A frame longer than `voxel.Planet.SpawnHitchMs` (50 ms) is logged as one line, of this form (the numbers made up):

`[Planet] PlanetActor_0 spawn frame at 7.71 s: 1204 ms. Game thread ms: the planet 217, its ocean 650, its terrain 12; the rest 325 (other actors, the render thread's wait, the editor). The longest steps: ocean: shore field 400, ocean init 108, terrain init 68, ...`

and the timeline's line gains "frames over 50 ms: N, the longest M ms". `FPlanetSpawnPart` and `FPlanetSpawnStep` (PlanetSpawnTimeline.h) are the tools: a part sets its timeline current for the steps under it, so any function under the ocean's or terrain's tick can note a step with one line. Nothing reads them back; outside a build they cost a pointer test.

**2. The climate snapshot on disk (`voxel.Land.ClimateCache`, 1).** A captured snapshot is written to `Saved/VoxelLand/Climate_<key>.vcm` (on a worker), keyed by the capture's key (the bake's climate base, the atmosphere's seed and model, its ground and surface water) with the atmosphere's sim settings (`ActiveSimConfig`'s properties as text, object references by path, hashed) and a version. A later capture with the same key takes it at once: the climate gate passes ~2 s sooner on every build of a planet built before (the home planet on every Play). The atmosphere still gets the bake's ground and restarts its sim, so the weather drawn is unchanged. The status line and the timeline say "snapshot, disk cache". The same snapshot every time also means the same biomes, dunes and shelf every visit (a GPU sim need not repeat itself exactly). **After changing CloudAtmosphere's sim code, delete the files** (or bump `PlanetClimateDisk::Version`); a settings change is in the key already.

**3. `APlanetActor::OnAtmosphereConfigured`.** Broadcast at every `ConfigureAtmosphere`, after the seed, model and floor are set and before any generation, with whether a generation follows (the atmosphere's first tick's, or the planet's for a changed seed or model). A host that sets the atmosphere's own properties does it there. Unified Universe set its scale a frame after the atmosphere had generated, so each spawn generated twice and restarted its sim once more; with the hook it generates once (Unified Universe D-304).

## Expected
- **The spawn frames:** unchanged by this stage (the measurement is the point), except one atmosphere generation and one sim restart fewer under Unified Universe.
- **The home planet on a second Play:** "climate" in the timeline ~2 s sooner, "snapshot, disk cache"; `initialized` and the first terrain correspondingly sooner.
- **A new planet:** as before, with the frame lines.

## Files
- `Source/VoxelPlanets/Public/PlanetSpawnTimeline.h`, `Private/PlanetSpawnTimeline.cpp`: `EPart`, `NotePart`, `NoteStep`, `Current`, `RollFrame`, `FPlanetSpawnPart`, `FPlanetSpawnStep`; `voxel.Planet.SpawnHitchMs`; the line's long-frame count.
- `Source/VoxelPlanets/Public/PlanetActor.h`: `FOnPlanetAtmosphereConfigured`, `OnAtmosphereConfigured`, `GetRunningSpawnTimeline`; `ClimateDiskKey`, `bClimateFromDisk`.
- `Source/VoxelPlanets/Private/PlanetActor.cpp`: the planet's part; the hook's broadcast; `PlanetClimateDisk` and `voxel.Land.ClimateCache` in `UpdateClimateCapture`; the outcome and status lines.
- `Source/VoxelPlanets/Private/OceanSphereActor.cpp`, `VoxelOceanSurface.cpp`: the ocean's part and steps.
- `Source/VoxelPlanets/Private/PlanetTerrainActor.cpp`: the terrain's and the land material's parts.

## Checked
- No shader touched. Local names checked against the classes' members (C4456/C4458).
- Not checked here (no toolchain): the build.

## The run to take with it
1. **Play twice** (the home planet). Send the log: the "spawn frame" lines and the timelines. The first run's frame lines say what the long frames are; the second's timeline should show "snapshot, disk cache".
2. **Fly to another planet** at speed and send the lines of its build.
3. The next stage takes the longest steps those lines name.
