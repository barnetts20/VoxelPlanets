# Stage WM3: the ocean on the water map

Design: `Design/WaterMap.md` §4 and "WM3 as built". The user's direction (2026-10-31): the lakes go inside the ocean's existing rings, not as separate lake meshes. A lake is a raised section of the same surface, so it meets rivers and the sea without a seam.

## What changed

### Ring vertices stand at the map's level (`VoxelOceanRings.usf`)

- **The level.** Each ring vertex reads its texel in the static layer's fifth slice. Since WM2, that slice is the coarse water map's, taken at the texel's own point (`VoxelOceanLakeAt`: a kept lake's level where Inside > 0, else the sea's). So a lake's level is the same at every ring.
- **One ring cell of dilation.** A vertex whose own texel isn't a lake's, but which has a lake texel among its 8 neighbours, takes the highest such lake's level. A triangle that crosses a lake's edge is then a lake triangle out to a cell past the edge, where WM2's shaping has raised the land over the level. The slanted triangles between two levels lie outside the lake.
- **No level cull.** W9b dropped any vertex next to a texel at another level. Each ring did this from its own texels, so a lake's water came and went with the camera's distance and drew as rectangular, flickering chunks. That cull is gone.
- **The land cull stays**, measured from the dilated level: 500 cm plus the slope bound (3.5) over 2.83 cells plus the wave reach. It only drops a vertex whose triangles all lie under the terrain. Dropping it entirely would cost overdraw: the surface pass discards, and with discard plus depth write, the GPU tests depth late.
- **The waves fade with depth.** The displacement is scaled by saturate(WaterDepth / max(2·|D|, 50 cm)). WaterDepth is the vertex's land under its water level. It reaches none at the shoreline and on land, so a crest can't climb over the shore.
- **The level goes to the surface pass.** The own pass's ring vertices carry 7 texture words, up from 6 (`VoxelOceanPages.cpp`). Word 6 holds the level.
- **The far sphere** is the sea's (level 0).
- **`voxel.Ocean.DebugRings 1`** colours each vertex:
  - green: a lake texel;
  - blue: raised to a neighbouring lake's level (the dilation);
  - red: the land cull would drop it (yellow or magenta with the others);
  - grey: sea;
  - white: no valid clip level.

### The surface pass discards another level's fragments (`VoxelOceanSurfacePass.usf`)

- `SurfaceVS` passes the vertex level on (`TEXCOORD4`, read when the layout has more than 6 words).
- `SurfacePS` compares it with the pixel's own water level: the cover truth's texel in the static layer, which now records `LevelHeld`. A fragment more than 100 cm from the pixel's level draws nothing. That is a slanted triangle between a lake and another body, or a lake triangle past the lake's edge. The discard sits at the end of the shader, after the derivatives.
- **The lake cap is retired.** W9b capped a lake's water where the bilinear of its texels' lake weights fell under a half. That edge moved with the texel size, so with distance. With WM2's land over the level outside the lake and the level discard in place, the cap isn't needed: `LakeCap` stays 1e9. Cover debug view 3 shows lakes in cyan, the sea in grey.

### Underwater in a lake (`OceanSphereActor.cpp`, `VoxelUnderwaterViewExtension.h/.cpp`)

- `UpdateUnderwater` reads `WaterMapAt` at the camera. Over a lake's water (Body ≥ 2, Inside > 0) it sets `bLake` and `LakeLevelCm`: the level over the ocean's sea sphere, the same offset the GPU's `VoxelOceanLevelOverSea` applies.
- In a lake, the underwater view uses the sphere at the lake's level:
  - the camera's height, the underwater sphere, the light levels, the caustics' grids and the meniscus foot all take that radius;
  - the water is calm (wave amplitude 0, no FFT);
  - the inland basins' test is skipped (the lake is the water there).

## Files

**VoxelPlanets/Shaders/Private:**
- `VoxelOceanRings.usf`: the level, the dilation, the land cull from it, the depth fade, word 6, the debug colours; the jump cull removed.
- `VoxelOceanSurfacePass.usf`: `TEXCOORD4`, `LevelHeld`, the discard, the lake cap retired.

**VoxelPlanets/Source/VoxelPlanets/Private:**
- `VoxelOceanPages.cpp`: the own pass's ring layout is 7 words.
- `VoxelUnderwaterViewExtension.h`, `.cpp`: `bLake`, `LakeLevelCm`, the lake's sphere.
- `OceanSphereActor.cpp`: the lake at the camera.

**VoxelPlanets/Tools/LandWaterHarness:**
- `water_harness.cpp`: the `rings` mode.
- `WM3_results/rings.log`.

## Checks

**The ring simulation** (`MAP=1 water_harness n512 512 1e6 rings`). Per site and ring cell size (16, 64 and 256 m, one texel per cell), the rings are drawn over that cell size's shaped terrain mesh twice:
- by W9b's rules: each vertex at its own texel's level, the jump cull, the land cull from that level;
- by WM3's rules: the dilation, the land cull from the dilated level, the level discard against the pixel's texel.

Both are compared with a perfect surface over the same mesh: the map's water wherever the mesh lies under its level, on 8 m pixels in 1.6 km windows.

| | W9b missing water | WM3 missing water |
|---|---|---|
| sea sites (6), all cell sizes | 0% | 0% |
| lakeshallow, 256 m cells | **17.6%** | 0% |
| lakeoutlet, 256 m cells | **1.2%** | 0% |
| other lake sites, all cell sizes | 0% | 0% |

Extra water is 0% for both. In the simulation, W9b loses lake water at coarse rings, where the jump cull eats a lake that spans only a few texels. That matches the screenshots: a lake present at one distance, partly gone closer, then all gone. WM3 loses none at any ring.

Not simulated: the waves' fade (in the editor, look at crests at the shore), and the pixel truth's own clip level. The truth picks its level by the pixel's footprint; the simulation took it at the ring's cell size.

**glslang** (`shader_check.sh`, DXC skipped) over Rings, SurfacePass, ClipStatic, UnderwaterPass and Clip: fails = 0.

**Not run:** DXC (refused in this session) and the plugin's C++ (UE). The editor build is the check.

## What to look at in the editor

- **Lakes at every distance.** Fly toward a lake from far away: its water should stay, at the same extent, from the far rings to the nearest. No rectangular chunks, nothing flickering.
- **Shorelines.** Sea crests should flatten into the shallows and not cross the shore terrain.
- **`voxel.Ocean.DebugRings 1`** near a lake: green over the lake, a blue band one ring cell wide round it, red only well up the banks.
- **Underwater in a lake:** dive into one. The surface overhead should sit at the lake's level, calm, with the water's fog and light, and no sea surface showing at sea level below.
- **Cost:** the ring and surface passes' GPU time against before (`stat GPU`). The discard costs a little early-Z on the ocean's own pass.

## Next

- **WM2b:** the land cache's coast channel and the material's beach and shelf bands.
- **W9c:** rivers in the map, joining lakes at their levels.
- Rivers scaled by the climate's runoff (needs a design pass with the user).

## Fix 1 (2026-10-31, after the user's first test)

**What the user saw:**
- the waves flat from above (still there underwater);
- lakes partly or wholly uncovered, varying with distance;
- shoreline coverage changing with distance;
- some lakes with no water at all.

**Causes found and fixed:**
- **Flat waves.** The fade scaled the displacement by depth / (2·|D|), which clamps every vertex's displacement to half the water's depth: over WM2's shallow shelves, the waves were flattened. It is now a fixed band: saturate(depth / `voxel.Ocean.ShoreWaveFade`), 3 m by default, 0 to switch it off (`RingWaveFade`, `VoxelOceanPages.cpp`).
- **Lakes missing from high up and past the rings.** Above `RingsMaxHeight` (40 km) the rings are off and the far sphere draws the whole sea. Below that, it draws everything past the outermost ring. It was at sea level, with lakes culled as land, so a lake there had no water. The straight edges in the screenshots are the outermost ring's edge.
  - `FarDepthCS` now writes two floats per far vertex: the depth and the map's level (`VoxelOceanMapLevelAt`: a kept lake's over its footprint, or within 1.5 far cells of it).
  - The far sphere stands at that level, culled by the land under it.
- **The level discard.** It now also drops slanted triangles exactly: `SurfacePS` reads the three vertices' levels by `SV_PrimitiveID` from the rings' buffers. This doesn't depend on the static layer, so it holds at any distance and from orbit.
  - `voxel.Ocean.LevelDiscard`: 2 (default) slanted triangles plus the pixel-level test, 1 slanted only, 0 none.
  - Under `voxel.Ocean.DebugCover`, discarded fragments are shown instead. View 3 colours them magenta (slanted) or red (off the pixel's level).

**Still open:**
- **The far sphere's chord sag.** At 128 cells a face on the 1,000 km test planet, its flat triangles sag up to about 20 m under the sphere mid-cell. From orbit, shallows within that depth show or hide depending on where they fall in a cell. `FarSphereCells` 256 cuts it to about 5 m. A per-pixel sphere depth would remove it.
- **W9a's coverage** (`voxel.Ocean.Cover`, on) still gives the water back as land where the static layer's coarse texels say land. It also pushes coarse terrain under the water where they say water. Both decisions use texels at the pixel's footprint, so they vary with distance. Compare with `voxel.Ocean.Cover 0`. WM2b/WM3b's coast channel (the fine coastline's e, the same at every distance) is the intended replacement.
- **Coarse terrain over shallow water.** A coarse terrain mesh can stand above a shallow lake's or sea's level where the fine terrain is below it. That is the terrain's detail level, not the water. The W9a push covers it within the clipmap.

**Files:**
- `VoxelOceanRings.usf`
- `VoxelOceanSurfacePass.usf`
- `VoxelOceanPage.usf`
- `VoxelOceanTerrainDepth.ush`
- `VoxelOceanPages.cpp`
- `VoxelOceanSurfacePass.cpp`

glslang: fails only on the known `VoxelOceanPage` `WriteCS` ID overflow (WM2's note); `FarDepthCS`, `RingCS` and `SurfacePS` compile.

## Fix 2 (2026-10-31): the ocean's lakes by the land's own lake rule

**What the user's logs showed:** `voxel.Land.WaterMap` over a large lake that the terrain is carved for, and that the debug view colours as a lake, reported no body within 20 km. So the coarse water map is missing some lakes. The ocean took its lakes from the map, so those lakes drew no water at any distance. Lakes the map does hold (body 565 at 265.4 m) drew correctly.

**Change (the user's suggestion: use the same logic as the lake colours):**
- `VoxelOceanLakeAt` now uses `VoxelLandLakeAt` whenever the bake's lakes are carved. That is the bake's lake level per cell, which the carve and the debug colours also use. The map is only a fallback.
- **`VoxelOceanLakeNearAt`:** a sample standing for an area also takes the level of any lake within its reach, checked at eight points around it.
  - The static layer uses half a texel's diagonal, with weight 0.5 in slice 4 for this margin. A margin texel gets the level and skips the basin sentinel, but not the lake's waves or shore.
  - The far sphere uses 1.5 far cells.
  - So small lakes aren't missed by coarse texels, and the triangles at a lake's edge stay flat.
- **The map's 16-bit lake ids:** a kept lake past them is now dropped and counted in the existing warning. Before, its id wrapped round into another body's, or into none.

**Still open:**
- Why the map misses those lakes. It builds its bodies from the same per-cell lake levels, so the cause is somewhere between the bake's arrays and the build. The shaping (WM2), `GetWaterAt` and the underwater lake check still read the map, so they miss those lakes too.
- Next step: the startup log's map line, and the warning if it appears.

**Files:**
- `VoxelOceanTerrainDepth.ush`
- `VoxelOceanClipStatic.usf`
- `VoxelOceanPage.usf`
- `VoxelOceanRings.usf` (comments)
- `VoxelLandWaterMap.h`

**Checks:** glslang fails only on the known `WriteCS` ID overflow; `watermap_check`: fails = 0.

## Fix 3 (2026-11-01): two layers

**Why.** With one mesh, each vertex can hold only one level. At far cells (12 km at 128 cells) and coarse rings, a lake within a cell of the sea or of another lake shares vertices with it. The slanted triangles had to be dropped, which left far-cell-sized square holes in the sea at coasts near lakes. Those squares shrank with `FarSphereCells` 256, which is how they were identified. No vertex level can avoid that.

**Change.** The own pass writes the grid twice (`RingLakeLayer`, 2 × `VertexCount`, the indices doubled with the lake layer offset):

- **The sea layer:** every vertex at the sea's level, with the land cull and the inland basins' sentinel as before W9b. A basin stays culled under a lake too.
- **The lake layer:**
  - **Rings:** a vertex stands at its texel's lake level, or at the highest neighbouring texel's level a ring cell away. Every other vertex draws nothing. There is no land cull.
  - **Far sphere:** `FarDepthCS` writes the level for a vertex in a lake, or for a vertex within 1.5 far cells of one when its ground stands above the level (on the lake's bank). Otherwise it writes `VOXEL_OCEAN_FAR_NO_LAKE`.

No triangle joins two levels within either layer.

**The surface pass** tests only the lake layer's fragments (`SurfaceLakeFirst` is its first triangle). It drops a fragment in two cases:
- the lake's weight there is under a half: the bilinear of slice 4's `y`, which is now the lake's weight at the texel. This is the debug colour's own test;
- the triangle joins two lakes' levels.

`voxel.Ocean.LevelDiscard` 0 turns both off. In `DebugCover 3`: cyan is the lake layer, grey the sea, red a lake fragment off its lake, magenta a slanted triangle.

**Defaults:** `voxel.Ocean.Cover` is now 0. W9a's texel-based coverage is retired by default because its texels' squares showed.

**Slice 4:** `x` is the lake level; `y` is the weight at the texel, at least 1e-3 wherever `x` holds. `z` and `w` are the calm, on the lake's own texels only.

**Not drawn:** the mesh path (the RealtimeMesh streams) draws the sea layer only.

**Still open:**
- Underwater detection in lakes still uses the map.
- Terrain detail level at shallow edges.
- The far sphere's sag (FarSphereCells 256 recommended).

**Files:**
- `VoxelOceanRings.usf`
- `VoxelOceanSurfacePass.usf`
- `VoxelOceanClipStatic.usf`
- `VoxelOceanPage.usf`
- `VoxelOceanTerrainDepth.ush`
- `VoxelOceanPages.cpp`
- `VoxelOceanSurfacePass.cpp`
- `VoxelOceanRingDraw.h`

**glslang:** only the known `WriteCS` ID overflow.

## Fix 4 (2026-11-01)

**From the user's DebugCover 3 shots after fix 3:**
- Two lakes drew only grey (the sea layer) with no cyan. One was the big below-sea basin lake, the other a sea-connected lake. Both read as at most 3 m over the sea, so fix 2's lagoon rule had handed them to the sea.
- Some small lakes drew no lake layer at all.

**Changes:**
- **The lagoon rule is removed** (`VoxelOceanTerrainDepth.ush`). With two layers, a lagoon draws at its own level in the lake layer, over the sea layer.
- **The lake layer's dilation** now checks every static texel within a ring cell (`VoxelOceanRings.usf`). A ring cell can be up to twice its static level's texel, so the eight neighbours a cell apart could step over a small lake's texel.

**Still open:**
- **Red (dropped) lake fragments at some lake edges.** The weight test uses the bilinear of texel-sampled weights, so it is only as fine as the static texels. If it still trims real lake area, the exact fix is the colour's own `VoxelLandLakeAt` per pixel for lake-layer fragments, which means binding the land parameters to the surface pass.

## Fix 5 (2026-11-01): which water is where, decided per pixel by the colour map's rule

**The paradigm, agreed with the user.** The meshes only say where water can be. Which water is at a pixel is decided per pixel, by the same rule the debug views' lake colour uses.
- **The meshes:** the rings' sea layer, and the same grid at each nearby lake's radius (the lake layer), with generous extents.
- **The rule:** `VoxelOceanLakeAtDirection` at the fragment's place (`SamplePoint`'s direction, planet frame). That is `VoxelLandLakeAt` at the sampling warp's point; the lake is where its weight is at least a half.
- **A lake-layer fragment** draws only where that lake is, at the fragment's own level (within 1 m), and not on a triangle between two lakes' levels.
- **A sea-layer fragment** draws only where no lake is.
- **Water level over the ground** is the depth test against the terrain.

Nothing about this depends on mesh or texel resolution, so it is the same at any distance.

**Cost.** Sea fragments skip the rule where the static layer marks no lake within a texel (bilinear lake weight 0). Lake fragments always evaluate it: one warp evaluation and four lake cells per pixel. Beyond the clipmap (orbit above `ClipMaxHeight`), every sea fragment evaluates it.

**Plumbing:**
- `FVoxelOceanDensityParameters` moved to `VoxelOceanDensityParameters.h` (new) and is included in `FVoxelOceanSurfaceParameters`.
- `IVoxelOceanRingDraw::FillLand_RenderThread` fills it from the density inputs the far job last brought.
- `PrepareDraw` returns false until those inputs exist.
- `VoxelOceanSurfacePass.usf` includes `VoxelOceanTerrainDepth.ush`.
- The old texel-weight test is gone.

**`DebugCover 3`:** cyan is the lake layer, grey the sea; red a fragment at the other water's place; magenta a triangle between two lakes.

**Still open:**
- Coarse terrain over thin shallow edges. The planned fix: compare the pixel against the land cache's height and push coarse terrain down.
- The far sphere's sag. The planned fix: an exact sphere depth per pixel.

**Files:**
- `VoxelOceanDensityParameters.h` (new)
- `VoxelOceanPages.cpp`
- `VoxelOceanRingDraw.h`
- `VoxelOceanSurfacePass.cpp`
- `VoxelOceanSurfacePass.usf`
- `VoxelOceanTerrainDepth.ush`

**glslang:** `SurfacePS` compiles with the stub `Common.ush`; the real engine `Common.ush` with the land includes is the editor's check. Only the known `WriteCS` overflow remains.

## Fix 6 (2026-11-01): the debug colour's second branch

**What the user saw.** A `DebugCover 3` shot of the big problem lake had no cyan and no red anywhere on it. So no lake-layer mesh existed there at all: the ocean's lake lookup returned nothing for this lake, while the debug colour showed it.

**Cause.** The debug views' lake colour has two branches:
- with the lakes carved (`LandHasWater`), `VoxelLandLakeAt`;
- otherwise, with the bake's lake levels bound, the level of the bake cell the warped point lies in.

The ocean had only the first branch, then fell back to the coarse water map, which (per the user's `voxel.Land.WaterMap` log) doesn't hold this lake.

**Change.**
- `VoxelOceanLakeAtLandPoint` now follows both branches. It uses the per-cell level, with the same cell function as `VoxelLandDebugCellOf`/`Index`, when `OceanLakeLevels` is set.
- `OceanLakeLevels` is a new `FVoxelOceanDensityParameters` member. `FillDensity` sets it where the bake's water field is uploaded.
- The map is now the last fallback.
- `FillLand_RenderThread` logs once per density which rule the surface's lakes follow: `[VoxelOcean] The surface's lakes: …`.

**Still open.** Why the map misses lakes that the bake's per-cell levels have. The shaping, `GetWaterAt` and the underwater lake check read the map.

**Files:**
- `VoxelOceanTerrainDepth.ush`
- `VoxelOceanDensityParameters.h`
- `VoxelOceanPages.cpp`
