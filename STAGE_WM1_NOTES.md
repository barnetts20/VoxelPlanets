# Stage WM1: the coarse water map in the bake

Design: `Design/WaterMap.md` §1 and "WM1 as built". Built while the user was away (2026-10-31: "Is there any other work we can stage while I am away?"). It doesn't depend on WM0's open look decisions, which concern the shaping (WM2).

## What changed

**Every bake now carries a coarse water map** (`FVoxelLandBake::WaterMap`, `WaterBodyLevel`). Per bake cell:
- **the body:**
  - 0: none;
  - 1: the sea;
  - 2 + k: kept lake k;
- **the signed distance** to that body's cell boundary: plus inside, minus outside, within 4 cells;
- **the levels** come from a table by body.

It is made from the bake alone (`BuildWaterMap`), wherever a bake becomes ready:
- the GPU bake's assembly;
- the CPU bake;
- a cache load;
- the climate's ice-shelf bake.

So the map exists before the first terrain sample. It is read at the sampling warp's point, as the lakes are.

**Nothing draws from the map yet.** The terrain, `GetWaterAt`, the ocean and the material are unchanged. WM2 (the shaping) and WM3 (the ocean) read it. Until then there is a debug view.

### The bodies (`VoxelLandWaterMap.h`)

- **The sea:** the sea-connected cells (`SeaBit`, with W5l's bridge, W5m's spill and the lagoons).
- **A lake:** its cells joined at one level, `FloodLakes`' rule. It is named by the kept lake whose id cell lies among them. A lake no kept lake names gets an id after them, with a warning; none were found on the test planet.
- **A land cell** takes the body whose boundary is nearest within the reach, else none.
- **Inland basins below sea level that hold no lake are land:** dry, as today.

### The distances

A Dijkstra over the interior cells, joined across the faces' edges, propagating the nearest boundary point. A boundary point is the midpoint between a body cell and a neighbour of another body.
- **Inside:** through the body's own cells.
- **Outside:** through land, from the land side.

Two details carry the accuracy:
1. A cell offers its neighbours every one of its own boundary points (a corner cell has several).
2. Points pass between cells within two 4-connected steps.

Against brute force on the test planet: mean error 0.0002 cells, p99 0.0002, max 0.13. The arcs are on the unit sphere and stored in cells, so the map doesn't depend on the radius. The two propagations touch disjoint cells, and the plugin runs them on two workers.

### The cell

One uint per padded cell:
- the body in 16 bits;
- the distance in 16 bits: offset binary, 1/4096 cell (0.75 m at 3 km cells).

The aprons take the interior cell holding their centre. Memory is 4 B per padded cell: 25.6 MB per bake at N 1024, and the shelf bake has its own.

### The sampler (`VoxelLandWaterMap.ush`, shared HLSL/C++)

`VoxelLandWaterMapAt(Q, N, Pad, RadiusM)` reads the four cells around Q. One cell past a face edge, it reads the next face's edge cell (`VoxelLandLakeCellIndex`'s rule). It returns:

- **Body:** of the bodies with water among the four cells, the one whose water cells carry the most weight. With no water cell among them, the body nearest the land cells. So a point next to a lake's cell is the lake's, as WM0 had it (the lake's weight over 0).
- **Level.**
- **Distance:** bilinear, a cell of another body or of none counting minus the reach.
- **Inside:** the bilinear of the cells' depths into the body, 0 outside it. This is WM0's shelf measure; it is positive over the whole footprint of the body's cells.
- **Weight.**
- **Gradient:** per metre, tangent, into the body.

The cells reach the code through `VOXEL_LAND_WATER_MAP(I)` and `VOXEL_LAND_WATER_LEVEL(B)`, the land code's convention (globals in the shaders, members on the CPU).

### Queries and debug

- `FVoxelLandBake::SampleWaterMap(BakePoint)`.
- `FVoxelTerrestrialDensity::WaterMapAt(Direction)` warps the point as `LandSurfaceAt` does.
- **`voxel.Land.WaterMap [radius km, 20] [seconds, 60] [half grid, 48]`** logs the map at the camera beside today's `GetWaterAt` there. It also marks a grid of points at the bodies' levels:
  - blue: the sea's water;
  - cyan: a lake's water;
  - yellow: land within a cell of a body.

  The points are depth tested.
- The bake's "ready" log line adds the map's lakes, its near-land cells and its time.

## Files

**VoxelPlanets/Shaders/Private:**
- `VoxelLandWaterMap.ush` (new): the layout, the bodies, the sampler.

**VoxelPlanets/Source/VoxelPlanets:**
- `Private/VoxelLandWaterMap.h` (new): the build, plain C++.
- `Private/VoxelLandWaterMapDebug.cpp` (new): `voxel.Land.WaterMap`.
- `Public/VoxelLandBake.h`: `FVoxelLandWaterMapSample`; `WaterMap`, `WaterBodyLevel` and the stats; `BuildWaterMap`, `SampleWaterMap`.
- `Private/VoxelLandBake.cpp`: the CPU host of the sampler, `BuildWaterMap` (the two propagations on `ParallelFor(2)`), `SampleWaterMap`, the calls on the three bake paths, the log line.
- `Private/VoxelLandClimate.cpp`: the shelf bake builds its map, after its sea fix-up and key.
- `Public/VoxelTerrestrialDensity.h`, `Private/VoxelTerrestrialDensity.cpp`: `WaterMapAt`.

**VoxelPlanets/Tools/LandWaterHarness:**
- `watermap_check.cpp` (new): the checks below.
- `water_harness.cpp`: `MAP=1` runs WM0's measures on the plugin's map.
- `WM1_results/`: the logs and the map's picture.

## Checks

**`watermap_check n512 512 1e6 ppm`** (the caves' test planet: R 1,000 km, N 512, 734 lakes in the dump's water levels): fails = 0.
- **Build time:** 0.27 s on one thread, 0.21 s with the propagations on two. At N 1024 the bodies' and the packing's passes take four times as long, and the propagations twice (they scale with the coasts' length); expect about 0.5 s on a bake worker.
- **Bodies:** every sea cell the sea's, every lake cell its lake's at its level, no land cell inside a body.
- **Distances against brute force:** as above.
- **Two threads give the same map** as one.
- **Across the faces' edges:** the distance changes by at most 1.3 m between points 1 m apart (3 km cells), and no body changes there.
- **The gradient against central differences:** within 0.5% (inside a square of cell centres; the bilinear's slope steps at the cells' lines); mean length 1.06.
- **At the cells' centres** the sampler returns the cell.

**WM0's measures on the plugin's map** (`MAP=1 water_harness … lod`, `WM1_results/lod_map.log` against `WM0_results/lod.log`):
- the mesh over the water, the films and the slope are unchanged within a few centimetres;
- the shoreline's movement is unchanged, except the shallow-lake site at 256 m cells (its centring moved by a few metres);
- with WM0's rule kept (a lake's water only where Inside > 0), the outlet valleys stay dry.

**glslang** compiles the sampler in an HLSL stand-in. A strict g++ (`-Wall -Wextra -Wshadow -Wconversion`) compiles the CPU host as `VoxelLandBake.cpp` has it: no warnings in the new files.

**Not run:** DXC (refused in this session) and the plugin's C++ (UE). The editor build is the check.

## What to look at in the editor

- **The log at spawn:** `[VoxelLand] Bake … ready …; water map: N lakes, M land cells near a body (t s)`, and no "lakes no kept lake names" warning.
- **`voxel.Land.WaterMap`** near a coast and near a lake:
  - blue points over the sea and cyan over lakes, at their levels;
  - yellow points on the land within a cell of a body;
  - the drawn coasts within about a cell of the boundary between blue and yellow.

  The map is coarse by design: where exactly the shore lies is WM2's fine coastline.
- **Nothing else should look different.**

## Next

**WM2:** the shaping in the land chain (CPU and GPU), replacing the lake's bench.
- The map goes to the GPU with the bake's buffers (the land parameters gain `LandWaterMap`, `LandWaterLevel`).
- The shaping layer at the end of the chain.
- `GetWaterAt` on the map's rule.
- The cache's coast channel.
- The material's bands.

**It waits for the user's sign-off on WM0's looks:**
- the lake extent;
- the shelf;
- beaches and the least slope;
- F_c;
- the cost.
