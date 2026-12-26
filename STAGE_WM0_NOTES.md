# Stage WM0: the water map's look test

Design: `Design/WaterMap.md`. The user agreed all four recommendations (2026-10-31, "1 agree, 2 agree, 3 agree, 4 agree"):
1. the coastline follows the terrain;
2. coast styles follow the terrain;
3. the sea and the lakes in one layer;
4. a look test first.

This is that test: the harness, the draft of the shaping, the measures and the pictures. Nothing in the engine changed.

## What was built

**`Tools/LandWaterHarness/water_harness.cpp`** works on the gully harness's planets: a dumped bake with the whole land chain, here the caves' test planet (`solve_harness 512 n512 dump 1e6`: R 1,000 km, cells 3.07 km, 232 kept lakes).
- **Modes:** `sites`, `views`, `lod`, `cost`, `probe`.
- **Every knob** comes from the environment (the head comment lists them).

**`Tools/LandWaterHarness/VoxelLandWaterShape.ush`** is the draft of WM2's layer, in the shared HLSL/C++ subset:
- the style (cliff or beach from the coast's own slope);
- the distance `d = e / max(g, g_min)`;
- the shaping (the target, the blend, the clamp of §3).

**The water map as WM0 makes it:**
- **The coarse map (§1):**
  - a lake where `VoxelLandLakeAt`'s weight is over 0, else the sea (level 0);
  - its distance inside the water cells by a 3-4 chamfer per face (WM1 jump-floods over the joined faces in the bake);
  - the sea's cells are those under 0 that aren't a lake (WM1: the sea-connected mask).
- **The fine coastline (§2):** the coast surface `s_c` is the whole land chain, **detail layer included**, at `F_c` = 20 m. The first run left the detail out and was wrong by hundreds of metres: from 20 km down to a metre, that layer carries much of the relief near a coast.
- **The shelf (new, from the probes):** every height near a body is lowered by `min(cap, slope × distance inside the body's cells)`:
  - lakes 3%, to 8 m;
  - the sea 0.5%, to 8 m.

  The probes showed why. Many lake beds lie at their level over whole cells: the solve fills the depressions and the rivers' floors through lakes lie at it. One of the shallow lakes was 0 to 1.5 m deep across 1.6 km of section, with no bed to show and nothing to keep a water surface off it.
- **A river's own water** (its level over the body's) is left to the river: no lake water down an outlet channel. That is W9c's to draw.

## What it shows

### The pictures (`WM0_looks/`; `WM0_views.png` is the contact sheet)

Four sites, each 1.6 km wide, as meshes of 2, 16, 64 and 256 m cells. The top rows are today: the water where it stands over the mesh. The bottom rows are shaped: the water where the map has it, over the shaped mesh. The red line is the map's coastline.

- **Sea, low coast and lowland flats:**
  - Today's water shows specks on land at 2 m, and its edge moves with every cell size: at 256 m the coast is a straight band across both land and sea.
  - Shaped, the edge is the red line at every cell size. Where the 256 m mesh stands over the map's water (the light tint), it is within the tolerance `CoverPS` pushes.
- **Sea cliff:** the same coast both ways. The style is a cliff, so the band is 40 m.
- **Lakes:** the map's lakes are **larger than today's drawn water.**
  - Many of today's lakes lie partly or wholly under the drawn terrain: the hills and the detail raise the margins over the level inside the bake's lake cells. One of the sites, where the bake has a lake, shows no water at all today.
  - The shelf takes the lake down to its bake extent, the way the hydrology (and the climate's surface map) already count it.
  - **This is the look decision WM0 brings back.**

### The measures (`WM0_results/lod.log`, `cost.log`, `cost_gate15.log`)

**The mesh over the water** (m: p99 / max), on 24 lines across the shore at each of 12 sites. Today's mesh is measured where today's finest has water, the shaped mesh where the map has it:

| Cells | Sea low today | Sea low shaped | Lake deep today | Lake deep shaped |
|---|---|---|---|---|
| 16 m | 0.00 / 0.69 | 0.00 / 0.13 | 0.00 / 0.14 | 0.00 / 0.01 |
| 64 m | 0.23 / 2.00 | 0.00 / 0.49 | 0.01 / 0.90 | 0.00 / 0.13 |
| 256 m | 3.57 / 10.5 | 1.80 / 10.1 | 2.38 / 3.78 | 0.00 / 0.74 |

Shaped, the coarse meshes stand a few times less over the water, always far under the tolerance at the distance they're drawn from (2 m at 1 km, 20 m at 10 km). That is the error `CoverPS` covers, so the map's coastline is what shows.

**The shoreline's movement** (where each mesh crosses the level, against the reference). Shaped, it is bounded by the mesh's cell, which is all a mesh can carry, so the per-pixel map decides the edge. Today it moved further than the cell. Medians, today | shaped:
- sea low: 64 m cells 20 m | 5 m;
- lowland flats: 64 m cells 12 m | 5.6 m, 256 m cells 182 m | 37 m.

**The films** (water under 10 cm within 300 m of the shore): 1 to 2.4% shaped, only the first metres off the shore, where a 1% slope holds under 10 cm. An outlet's lake was 11.6% today.

**The slope:** unchanged (p99 and max within 0.03 of today's everywhere). The shaping never steepens beyond the terrain's own, so the mesher's empty test keeps its bound.

**The cost** (CPU, one thread):
- **Near a shore:** the coast surface's second evaluation makes a sample 2.3 times as dear (1.8 times with the gate at 15 m).
- **2 km inland on a low coast:** 1.55 times (1.3 times with the gate at 15 m).
- **Elsewhere:** the gate skips it.
- **For WM2 to decide:** the gate by the coarse map's distance rather than the height alone, and `s_c` from the sample's own octave sums where its footprint is finer than `F_c`.

## The knobs as tested

`F_c` 20 m; least slope across the shore 1%; beach 0.3 as steep as the terrain at the shore; band 250 m (cliff 40 m); a cliff from the coast's slope at 15% (to 30%; 9% where the bake's relief is 300 m or more); the clamp within 60 m; `g_min` 0.004.
- The bake's relief alone first called every lake in a mountain basin a cliff, though its shore was flat. The coast's own slope decides now.

## Limits of the test

- The faces' edges aren't joined in the chamfer; the sites keep 8 cells from them.
- Inland basins under 0 count as sea here (WM1's mask makes them no body).
- The CPU path only. The GPU's cost is WM2's to measure in the editor.

## For the user's sign-off

1. **The coast follows the terrain** at a 20 m band-limit (the red lines in the pictures).
2. **Lakes fill to their bake extent:** larger than today's drawn water, and present where today the drawn terrain stood over the level.
3. **The shelf:** lakes 3% to 8 m deep, the sea 0.5% to 8 m, then the bake's own bathymetry. **Beaches:** at least 1%, 0.3 as steep as the terrain.
4. **Then WM1** (the coarse map in the bake, replacing the shore field) and **WM2** (the shaping in the land chain).
