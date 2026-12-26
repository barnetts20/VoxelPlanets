# Stage W9b: lakes drawn by the ocean's own surface

Design: `Design/InlandWater.md` §1–§3 and "W9b as built". The decisions are the user's of 2026-10-31 ("I agree with all four of your suggestions"): one water surface (the ocean's rings at each texel's water level), and coverage from one truth (W9a, built and staged by the user: "looks good so far lets continue").

## What changed

**The kept lakes now show.** Before W9b the terrain carved their beds below their level and nothing drew the water.

1. **A fifth slice in the clipmap's static layer** (`VOXEL_OCEAN_CLIP_STATIC_SLICES` 5, `VoxelOceanClipmap::StaticSlices`). Per texel:
   - **the water's level** (cm over the sea sphere): a kept lake's wherever its weight is over 0, that is within a bake cell of its water; else 0, the sea;
   - **the lake's weight** (`VoxelLandLakeAt`). GetWaterAt calls a point lake water where the weight is at least 0.5 and the level is over the ground;
   - **the calm** of the long bands and of band 2 (0 on the open sea).

   The lake comes from the same shared code as the density's carve and `GetWaterAt`: `VoxelLandLakeAt` at the sampling warp's point of the texel's direction (`VoxelOceanLakeAt`, `VoxelOceanTerrainDepth.ush`). So what is drawn matches the queries.
2. **On a lake texel the static layer's other slices are the lake's:**
   - the depth the waves feel is under its level;
   - no shore field or coastal field, so the sea's surf and its drain toward inland basins stay off lake water;
   - no inland-basin sentinel: a lake in a basin below sea level is water at its own level.
3. **The rings' vertices** (`VoxelOceanRings.usf`):
   - each stands at its texel's level, raised along the radial. The sample point stays on the sea sphere: the clipmap's plane projects along the radial, so its lookups are unchanged;
   - the land cull is measured from that level;
   - a vertex whose level differs by more than 1 m from any of its eight neighbours (one body's edge against another's) draws nothing, so no triangle joins two levels. That edge lies past the lake's bank, a bake cell out, under land standing above both. The far sphere stays the sea's.
4. **Lake waves:** `FVoxelOceanShore` gains `Calm`, read from the static layer by `VoxelOceanClipShoreOf`. `VoxelOceanFFTEvaluate` scales the sea state's long bands by `1 − Calm.x` and band 2 by `1 − Calm.y`.
   - **On a lake:** no long bands; band 2 at 35%; the short chop (band 3) whole. These are `VOXEL_OCEAN_LAKE_LONG_KEEP` and `_SHORT_KEEP` in `VoxelOceanClipStatic.usf`.
   - The clipmap's foam, whitecaps and slope variance follow, since they come from the same evaluation.
   - Calm is stored as the share removed, so an unwritten texel (zeros) has the open sea's waves.
5. **The coverage at the water's level** (`VoxelOceanSurfacePass.usf`):
   - **the truth** (`VoxelOceanCoverTruthAt`) also returns the texel's level (whatever `voxel.Ocean.Cover` is) and a lake's cap: the water is no deeper than `(weight − 0.5) × 20 m`. So the edge is where `GetWaterAt`'s is, even where the lake's flat level reaches out over an outlet valley lower than it;
   - **`CoverPS`** tests the mesh against the level there (a quick level-only read first, so most pixels stop after one fetch) and pushes only inside a lake's edge;
   - **`SurfacePS`'s** bed (A7's "is what's behind under the water") is measured from the level, not the sea's: before, a lake bed read as dry land and the lake drew as hidden deep water;
   - the edge, the land given back and the bed's path all take the capped depth.

## Files

**VoxelPlanets/Shaders/Private:**
- `VoxelOceanClip.ush`: `VOXEL_OCEAN_CLIP_STATIC_SLICES`.
- `VoxelOceanClipShore.ush`:
  - the fifth slice `S4` in `FVoxelOceanClipStatic` (at, bilinear);
  - `VoxelOceanClipStaticWaterAt`, `VoxelOceanClipStaticTexelOf`, `VoxelOceanClipStaticLakeBilinear`;
  - `VoxelOceanClipShoreOf` sets `Calm`, and `BedDepth` under the level;
  - the slice index in the W9a land read.
- `VoxelOceanWaves.ush`: `FVoxelOceanShore::Calm` (set in `VoxelOceanShoreNone` and `VoxelOceanShoreAt`); the sea state calmed in `VoxelOceanFFTEvaluate`.
- `VoxelOceanTerrainDepth.ush`: `VoxelOceanLakeAt`, `VoxelOceanLevelOverSea` (the bake's metres about the land's sea level to cm over the ocean's sea sphere).
- `VoxelOceanClipStatic.usf`: the lake, the fifth slice, the lake's depth and shore.
- `VoxelOceanRings.usf`: the level, the land cull from it, the level-jump cull.
- `VoxelOceanSurfacePass.usf`: the truth's level and cap, `VoxelOceanCoverLevelAt`, `CoverPS`, the bed's test.

**VoxelPlanets/Source/VoxelPlanets/Private:**
- `VoxelOceanClipmap.h`: `StaticSlices`.
- `VoxelOceanPages.cpp`: the static array with `StaticSlices` slices a slot; made again if an older one has another count.

## Checks

- **glslang** (`shader_check.sh` over `VoxelOceanClip`, `VoxelOceanClipStatic`, `VoxelOceanDisplace`, `VoxelOceanPage`, `VoxelOceanRings`, `VoxelOceanSpray`, `VoxelOceanSurfacePass`, `VoxelUnderwaterPass` and `VoxelOceanShoreBuild`, plus the material's stand-ins, which include the shore code): fails = 0.
- **HLSL 2021:** no struct-valued `?:` (the static pass's shore choice is an `if`).
- **DXC wasn't run** (refused in this session); the editor's compile is the check.
- **The C++ isn't compiled here.**

## What to look at in the editor

- **A kept lake** (fly to one: the hydrology debug view shows them) from close up out to a few kilometres:
  - the water at its level with small chop and no swell, its edge on the shore's bench;
  - no water wall where the lake's outlet valley leaves it;
  - no sea-level water under or around it.
- **The edge against the terrain's detail levels,** as W9a did for the sea.
- **Known limits (W9b2 next):**
  - **lake waves are one setting for every lake:** the fetch from the lake's size and the wind comes next;
  - **diving into a lake shows no underwater view:** the underwater pass still knows only the sea;
  - **`CoverPS`'s push** keys on the camera's height over the sea, not over the lake it is in;
  - **the CPU's wave queries** (buoyancy) on a lake still answer for the sea's level;
  - **lakes past the clipmap's rings** don't draw (the far sphere is the sea's): the terrain material's far water is W9c;
  - **lake shores have no surf.**

## Fix round 1 (2026-10-31)

The user, after the first build, in the unlit view (the ocean's water draws black there; the terrain's light blue is its own lake and shelf colouring, so light blue means water missing): "we still have z fighting and coverage issues … coverage changes based on camera range, near the surface its pretty much fully dissapeared". The screenshots show two failures.

### 1. Lake margins centimetres deep (fixed: a look change to the land)

**The cause:** the shore's bench (`VoxelLandLakeShore`) eased the bed toward the level within 2 × `LakeShoreBand` (6 m at the default) on both sides of the waterline. Under the water it crushed a margin's depth cubically:
- a metre of water was left at 7 cm;
- three metres at 1.5 m.

Wide margins of every lake were a film of water a few centimetres thick. No surface can be drawn against terrain that close at any detail level, and W9a's 10 cm edge fade made it nearly transparent too.

**The fix:** under the level the bench is a quarter as wide (`VOXEL_LAND_LAKE_BENCH_UNDER` 0.25: 1.5 m at the default). The margins keep the bed's depth, and the waterline stays smooth (the ease's slope is 0 at the level from both sides). The beach above the level is unchanged.
- Shared code: the terrain, the land cache, the material and `GetWaterAt` all follow.
- No rebake: the carve is per sample.

### 2. The truth too coarse at grazing views (fixed)

`SurfacePS` picked the truth's clipmap level by the pixel's longer footprint, which grows without bound along a grazing view. From altitude, or looking along a shore, the coarse levels' texels blend a coast's land into its shallows, and gave them back as land a texel wide: the light-blue fringes along the coasts.
- The truth now reads at the narrower footprint (across the view).
- `CoverPS` reads at the distance times the pixel's angle, not divided by the view's cosine.

### 3. Water missing near the camera, by ring level (not found yet: debug views added)

The straight edges in the screenshots are ring-level boundaries: the coarser rings have the lake's water, the finer ones near the camera don't, even over deep water.
- Reading the code didn't find it: the level read, the land cull from the level, the level-jump cull and the truth all check out on paper.
- Two debug views now show where it goes wrong:
  - **`voxel.Ocean.DebugRings 1` with `voxel.Ocean.DebugCover 4`:** the rings cull nothing by the land or the levels, and colour each vertex by what it would have been culled for:
    - red: under land;
    - blue: a neighbour at another level;
    - green: a lake's level (so yellow is a lake vertex under land);
    - white: an invalid clipmap level;
    - grey: a sea vertex kept;
    - magenta: the far sphere.
  - **`voxel.Ocean.DebugCover 1/2/3`:** `SurfacePS`'s decision per water fragment, in flat colours for the unlit view. Nothing is given back.
    - **1:**
      - red: given back as land;
      - green: the truth's edge;
      - yellow: the fade by the thickness behind;
      - blue: no truth;
      - white: CoverPS pushed the terrain behind back.
    - **2:** the truth's water depth (blue, light to dark over 0–20 m; red land).
    - **3:** the water's level (cyan a lake's, grey the sea's).

**Files:**
- `VoxelLandCarve.ush`;
- `VoxelOceanRings.usf`;
- `VoxelOceanSurfacePass.usf` (the debug views, the truth's footprint);
- `VoxelOceanSurfacePass.cpp` (`voxel.Ocean.DebugCover`, `SurfaceCoverDebug`);
- `VoxelOceanPages.cpp` (`voxel.Ocean.DebugRings`, `RingFrame0.w` 2).

glslang over the rings, the surface pass, the land cache writer, the mesher, the density check and the material's stand-ins: fails = 0.
