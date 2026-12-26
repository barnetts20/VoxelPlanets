# Stage WM2: the coasts shaped by the water map

Design: `Design/WaterMap.md` §2, §3 and "WM2 as built".

The user signed off WM0's looks on 2026-10-31 ("yea sounds good, lets do it"):
- lakes fill to their bake extent;
- the shelf: lakes 3% to 8 m, the sea 0.5% to 8 m;
- beaches at least 1%, 0.3 as steep as the terrain, over a 250 m band (40 m on cliffs);
- the coastline at a 20 m band-limit;
- about twice the terrain's sampling cost at coasts.

The user's screenshots after WM1 showed the cause WM0 had found: the shallow interiors of filled lakes, beds within a metre of the level, drawn or not by each detail level's rounding of the terrain.

## What changed

**The terrain near the sea and the kept lakes is shaped**, on every host:
- the mesher (GPU);
- the density check;
- the land surface cache;
- the ocean's terrain depth;
- the CPU density: collision, `GetWaterAt`, the cave bake.

All run one shared function, `VoxelLandCoastShapeAt` (`VoxelLandCoastShape.ush`). It is the last step of the land chain, after the detail:

1. **The body:** the coarse water map (WM1) at the sampling warp's point.
   - No body leaves the surface alone.
   - So does a lake whose cells' footprint doesn't reach the point (the map's Inside is 0): an outlet valley lower than its lake stays dry.
   - So does the sea more than 2 cells from its cells. A basin below sea level that far out is dry, as the ocean draws it. Nearer ones are the sea's already (the bake's sea bit bridges 3 cells, and the ocean's shore field uses the same bit). So the terrain, `GetWaterAt` and the ocean agree.
2. **The shelf:** every height near the body comes down by `min(cap, slope × Inside)`:
   - lakes 3% to 8 m;
   - the sea 0.5% to 8 m.
3. **The gate:** a sample more than 60 m from the level after the shelf keeps its surface.
4. **The coast surface `s_c`:** the whole chain again at the fixed 20 m footprint, detail included, less the shelf; `e = s_c − L`, `d = e / max(g, 0.004)`. Every detail level evaluates the same `s_c`, so the coastline is one line.
5. **A river's own water** (its level 0.5 m over the body's) is left to the river.
6. **The shape (WM0's):**
   - the style from the coast's slope (and the bake's relief);
   - the beach or shelf target;
   - the blend over the band;
   - the clamp, so the terrain crosses the level where `e` does.

**The gradient:** the shaping gives its slope in the surface (`ShapeScale`) and its own gradient (`ShapeGradient`), as the carve does. The land cache's writer applies them, so the cached normals follow the shaped terrain.

**The lakes' shore bench is off while shaping:** `LakeShoreBand` is set to 0; the bed stays. The shaping replaces the bench.

**`GetWaterAt` follows the map:** the map's body over the shaped ground (the sea only where the map has it), else a river.
- An inland basin below sea level is now dry, as the ocean already drew it.
- Off (`bShapeCoasts` false): the old rules.

**The review's fixes** (a second reader went over the change):
- the shelf's gradient is now 0 where there is no shelf (it tilted cached normals by 0.5% within 4 cells of the sea);
- the sea reaches 2 cells from its cells, no farther. Before, it reached the map's 4, so basins 3 to 4 cells inland were shaped as sea floor and `GetWaterAt` called them sea, where the ocean draws them dry. Restricting the sea to its cells' footprint, as lakes are, was tried and measured. It cut off low coasts, whose drawn shoreline lies hundreds of metres outside the bake's sea cells.

**The ocean's lakes follow the map** (`VoxelOceanLakeAt`): a lake over its cells' footprint, weight 1. So W9b's level layer, its coverage and its lake cap match the shaped terrain and `GetWaterAt`. The rest of the ocean is WM3's.

**New settings** (`FVoxelTerrestrialSettings`, "Terrestrial|Coasts"; they are in the sample settings' hash, so a change rebuilds the density):

| Setting | Default |
|---|---|
| `bShapeCoasts` | true |
| `CoastBandLimit` (m) | 20 |
| `BeachSlopeScale` | 0.3 |
| `CoastMinSlope` | 0.01 |
| `BeachBand` (m) | 250 |
| `CliffBand` (m) | 40 |
| `CliffSlope` | 0.15 |
| `CliffRelief` (m) | 150 |
| `LakeShelfSlope` | 0.03 |
| `LakeShelfDepth` (m) | 8 |
| `SeaShelfSlope` | 0.005 |
| `SeaShelfDepth` (m) | 8 |

Fixed in the shader:
- the bed's steepness near the shore, 1;
- the clamp's reach, 60 m;
- g_min, 0.004;
- the gate, 60 m (`VoxelTerrestrialDensityDetail::CoastGateM`).

**The map on the GPU:** `FVoxelLandBakeGPU::WaterMap` and `WaterLevel`, uploaded once by `VoxelLandGPU::GetParameters` when the density shapes. The land parameters gain:
- the buffers `LandWaterMap` and `LandWaterLevel`;
- `LandHasWaterMap`;
- three float4s of knobs (`LandWaterShapeA`, `LandWaterShapeB`, `LandWaterShelf`).

**The material** has no map. Its analytic per-pixel fallback leaves the surface unshaped (`LandHasWaterMap` 0 in `VoxelLandMaterialAccess.ush`); the cache path carries the shaping.

## Files

**VoxelPlanets/Shaders/Private:**
- `VoxelLandCoastShape.ush` (new): the shaping.
- `VoxelLandWaterMap.ush`: no include guard for the functions (two CPU hosts can share a unity translation unit); the macros guarded each.
- `VoxelDensitySample.ush`: the includes; `VoxelLandHeightDF` shapes; `FVoxelLandHeight` gains `Coast`, `ShapeScale`, `ShapeGradient`, `WaterBody`, `WaterLevel`.
- `VoxelLandCacheWriter.ush`: the gradient through the shaping.
- `VoxelLandMaterial.ush`: the same (a no-op without the map).
- `VoxelLandMaterialAccess.ush`, `VoxelLandMaterialAccessEnd.ush`: the map's stand-ins.
- `VoxelLandParameters.ush`: the new inputs.
- `VoxelOceanTerrainDepth.ush`: `VoxelOceanLakeAt` on the map.

**VoxelPlanets/Source/VoxelPlanets:**
- `Public/VoxelLandSettings.h`: the settings.
- `Public/VoxelDensityGPU.h`: the GPU data's fields.
- `Public/VoxelTerrestrialDensity.h`, `Private/VoxelTerrestrialDensity.cpp`:
  - the constants;
  - the bench off;
  - the CPU sampler's members and includes;
  - `LandSurfaceAt` shapes;
  - `GetWaterAt`'s rule.
- `Private/VoxelLandGPU.h`: the shader parameters; the bake's GPU buffers.
- `Private/VoxelLandBake.cpp`: the settings' hash; `GetParameters` binds the map.

**VoxelPlanets/Tools:**
- `LandGullyHarness/gully_harness.cpp`: the harness's land hosts gain the new inputs.
- `LandWaterHarness/water_harness.cpp`: `parity` mode.
- `LandWaterHarness/WM2_results/parity.log`.

## Checks

**Parity** (`MAP=1 PARITY_N=21 water_harness n512 512 1e6 parity`): the plugin's shaping, run in the harness's CPU sampler, against WM0's own code on WM1's map. 15,876 samples at 12 sites, footprints 2, 16 and 64 m, 12,850 inside the gate.
- **Heights:** max difference 0.3 mm, mean 0.01 mm. So WM0's pictures and measures hold for the plugin:
  - the mesh over the water;
  - the shoreline's movement bounded by the mesh's cell;
  - the films;
  - the slope.
- **The coastline's guarantee:** no shaped height on the wrong side of the level within 60 m of the coastline (|e| > 5 cm), at any footprint.
- **The gradient** (`ShapeScale` × the surface's slope + `ShapeGradient`) against 2 m differences:
  - median error 0.004 m/m;
  - p99 0.12 m/m;
  - max 0.25 m/m.

  The rest is what the analytic form leaves out: the coast's slope `g` varies under `d`, the style follows the relief, and the clamp has kinks. Those are a percent of the shaped points, at most about 7° of the cached normal.

**glslang over every .usf of both plugins:** fails = 0, except the SPIR-V ID overflow below. That includes:
- the mesher;
- the density check;
- the land cache writer;
- the ocean's passes;
- the underwater pass;
- the terrain material's three stand-ins.

**The one glslang failure:** `VoxelOceanPage.usf` `WriteCS`, the ocean's tile/page path (off by default; the rings draw), reports a SPIR-V ID overflow. The second evaluation of the land chain, inlined, takes its SPIR-V past the ID limit. DXIL (D3D12) has no such limit, so the editor's build on Windows is unaffected; a Vulkan target would fail on that entry.

**Not run:** DXC (refused in this session) and the plugin's C++. The editor build is the check.

## What to look at in the editor

- **The lake from the screenshots, at the same distances:** its water at every distance, no light-blue (the terrain's own lake colour) through it.
  - **The shelf:** 3% from the bake cells' boundary, so a lake's margin deepens by 3 m every 100 m to 8 m.
  - **Larger lakes:** they fill to the bake's extent, where the drawn terrain stood over the level before.
- **Sea coasts:** beaches on low coasts, cliffs kept on steep ones, a shelf 0.5% deep off the shore.
- **`GetWaterAt`** at an inland basin below sea level: dry now.
- **The cost:** `stat gpu`'s mesher rows near coasts against inland. The shaping evaluates the chain twice within 60 m of a body's level, at the 20 m footprint whatever the sample's. Coarse meshes near coasts pay the most.
- **Known gaps:**
  - The ocean draws lakes with W9b's machinery: the ring culls, the camera-height push and no underwater view. That is WM3.
  - The terrain material's analytic fallback isn't shaped (the cache is).
  - Near cliffs the cached normals can be off by a few degrees.

## Next

- **WM3, the ocean on the map:**
  - the levels from the map at each vertex;
  - coverage per pixel from the shaped terrain;
  - no culls;
  - underwater in lakes;
  - the shore field's consumers moved to the map.
- **WM2b:** the cache's coast channel (e, d) and the material's beach and shallow bands.
