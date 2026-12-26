# Stage P1m: background builds to a GPU budget; bakes prepared ahead

Owner, 2026-12-08 17:53 (Unified Universe D-310): "when you are inflight and spawn a planet there is noticable hitching, we would like for it to be seemless." Under D-304's approval for spawn work in VoxelPlanets; delivered uncommitted.

## The problem (the log of 2026-12-02, an in-flight spawn)

- The GPU bake's frames, while the planet was awake: 150-220 ms each, none of it the planet's game thread. The bake was sized for a build the player waits on: the plate pass at `voxel.Land.BakeCellsPerFrame` (6 x 1024^2 cells in two frames), the solve at up to 16 steps a frame (`voxel.Land.SolveStepCells`), the routing recorded in one frame (`voxel.Land.SolveRouteAhead`).
- A 784 ms frame after Initialize: the terrain's first fill meshes at the pages' burst (`voxel.Render.BrickMeshBatches` x 4, no GPU feedback on a first fill), with the first draws of its materials.
- The frame lines couldn't say whether a long frame was the GPU's or the render thread's.

## What changed

**Background builds** (`APlanetActor::SetBuildInBackground`; off by default: a planet the host doesn't mark builds as before).
- `VoxelBuildBudget` (new, `Private/VoxelBuildBudget.h/.cpp`), `voxel.Planet.BuildGpuMs` (4; 0 off): a background build's render commands bracketed by GPU timestamps (RQT_AbsoluteTime, as the ocean's W8f), read back two frames later without waiting.
  - Its scale (1/1024..1, first 1/16, kept between builds): the share of the per-frame work counts that fits the budget, set by each frame that ran at a known scale from what it cost (so the readback's lag doesn't compound).
  - Its debt: a frame over the budget adds its overspend; frames that dispatch nothing pay the budget off it (`CanDispatch`), so an indivisible unit (one solve step, one plate chunk) averages to the budget.
  - No timestamps back (16 dropped, none read): a fixed 1/8, no debt.
- `FVoxelLandBaker::SetBudgeted`: plate chunks at the budget's share when the GPU bake starts (at least 64k cells); the solve's steps and loop iterations scaled each frame (`VoxelLandSolve::FJob::WorkScale`, `DidScaledWork`); the routing by loops (`bRouteAhead` off: the same fixed point, S1); a frame skipped while the debt is paid. The bake's log adds "baked in the background: build budget ...".
- The planet forwards its setting to its terrain: `FVoxelBrickTerrain::SetBackgroundFill` (VoxelPlugin): the first fill meshes at the GPU feedback's rate.

**Bakes prepared ahead** (SHIPS_PLANETS.md §3.1 layer 3, the bake part).
- `VoxelLand::PrepareBake(Settings, SeaRadius)` each frame while wanted (most wanted first), `TickPreparedBakes()` once a frame: one unfinished bake advances at a time, budgeted; unfinished ones not asked for in `voxel.Land.PrepareKeepSeconds` (10) dropped; finished ones kept up to `voxel.Land.PreparedBakes` (2), the oldest out first (and in the disk cache, as any eroded bake). `ReleasePreparedBakes()` when a world ends.
- `APlanetActor::TickLandBake` takes the prepared baker for its key (`TakePreparedBaker`), finished or not: "[Planet] ...: its bake ... was prepared ahead (ready / still going)". No bake runs twice.

**The frame lines** end with the GPU's last frame (`RHIGetGPUFrameCycles`): near the frame's length, the GPU held it; far below, the render thread did.

## Files

- `Private/VoxelBuildBudget.h/.cpp` (new).
- `Public/VoxelLandBake.h`, `Private/VoxelLandBake.cpp`: `SetBudgeted`, the gates and scopes in `FVoxelLandBaker::Tick`, `StartGpu`'s chunks and routing, `TickSolve`'s scale, the prepared bakes, two cvars.
- `Private/VoxelLandSolve.h/.cpp`: `WorkScale`, `DidScaledWork`.
- `Public/PlanetActor.h`, `Private/PlanetActor.cpp`: `SetBuildInBackground`, the prepared baker, the terrain's background fill.
- `Private/PlanetSpawnTimeline.cpp`: the GPU column.
- VoxelPlugin `VoxelBrickTerrain.h/.cpp`: `SetBackgroundFill`.

## Not verified

Not compiled (no engine where it was written). Unified Universe UE-119.
