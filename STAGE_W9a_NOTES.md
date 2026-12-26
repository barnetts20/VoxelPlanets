# Stage W9a: the sea's coverage from one truth

Design: `Design/InlandWater.md` §3 and "W9a as built". The user agreed the four decisions on 2026-10-31 ("I agree with all four of your suggestions"); the second was "W9a first: coverage done right for the sea", before lakes and rivers depend on it.

## The problem

Where the sea showed was decided by the terrain mesh's depth against the water's, pixel by pixel. That goes wrong in three ways:
- **Coarse bricks** cut flat shores in a different place at each detail level. A brick poking above the water hid it; one dipping under let water onto land.
- **The two surfaces are nearly level** at the waterline, so at grazing views their depths fight.
- **The waterline fade** (W5d) widened with distance (0.2% of it) to hide the fighting, so far shores went soft and showed the bed through.

## What changed

The ocean's own pass now decides coverage from one truth: **the terrain depth in the clipmap's static layer** (S0.z, the land surface cache's ground, band-limited to the level's spacing). That depth is already written for the waves. Three pieces:

1. **`CoverPS`, a full-screen pass before the surface** (after `BehindCS` copies the depth). It acts on a terrain pixel when all of these hold:
   - the mesh stands within the **tolerance** of sea level;
   - the truth says the ground there is under the sea;
   - the mesh is within the tolerance of that ground.

   That is a coarse brick standing up through the water, or one level enough with it to fight. The pass pushes the pixel's depth back along the view to the truth's ground (at least 5 cm past the mesh), so the water in front passes the depth test, and it marks the pixel.
   - Everything else keeps its depth: real hills, objects in deeper water, anything the truth doesn't hold.
   - The colour and depth the water shows through stay the scene's copy, so the bed looks the same.
2. **`SurfacePS` reads the truth at its own displaced point.** From the wave's height over the ground it gets the water's true depth. Where the mesh behind is the truth's ground within the tolerance:
   - **the edge** fades out over 10 cm of that depth (`VOXEL_OCEAN_SURFACE_COVER_BAND`). That is the same width on the ground at every distance, whatever the terrain's detail level.
   - **where the depth is gone** (the truth says land, even where a coarse brick dipped under the sea), the pixel gives back what was behind, undimmed, and marks itself.
   - **the bed's path** through the water is the truth's depth where the mesh itself is dry. Before, a pushed brick read as "above the sea" and A7 drew deep water over it.
   - **the intersection foam** ignores a point in front of the water (a pushed brick) as a contact.
   - **Elsewhere** (a rock or object the truth doesn't hold, a cliff's foot, past the clipmap) the fade by the thickness behind works as before.
3. **`RestorePS`, a full-screen pass after the surface.** Wherever a mark is left (a push no water drew over, or a pixel given back as land) it puts back the depth from before the ocean. So the depth past the ocean is the terrain's there for `SelfLitCS`, translucency and fog.
   - The marks are an R8 target the size of the scene: `CoverPS` writes 1, and `SurfacePS` writes 0 where the water drew or 1 where it gave back land.
   - Nothing discards in `SurfacePS`, so its early depth test is kept.

**The tolerance** (`voxel.Ocean.CoverTolerance*`) is the terrain's detail-level error: 0.2% of the distance (2 m at 1 km), at least 0.3 m and at most 50 m.
- A brick's cells are 1/40 to 1/80 of its distance at the defaults (16 cells a brick, splitting at 2.5 brick sizes).
- A coarse level's surface sits within a fraction of a cell of the true ground on gentle shores.

**Where the truth holds:** wherever a valid clipmap level holds the pixel, picked by its footprint and blended toward the next level as the clipmap's lookups are. It fades out over the outermost level's edge, and the old behaviour takes over past it.
- An inland basin's sentinel (−1e6) reads as land 5 m up, so its bilinear blend stays a shore.
- `CoverPS` pushes only with the camera at least 2 m above the sea: from in the waves or under them the water is seen from below. The truth's edge and land still apply there.

## Files

**VoxelPlanets/Shaders/Private:**
- **`VoxelOceanSurfacePass.usf`:**
  - the new parameters `SurfaceViewToSample`, `SurfaceCover`, `SurfaceCoverOn`, `SurfaceCoverMark`;
  - `VoxelOceanCoverTolerance`, `FVoxelOceanCoverTruth`, `VoxelOceanCoverTruthAt`;
  - `CoverVS`, `CoverPS`, `RestorePS` (with `VOXEL_SHADER_ENTRY` lines);
  - in `SurfacePS`:
    - the truth;
    - the bed's path;
    - the contact gate;
    - the edge;
    - a second target `OutMark` (`SV_Target1`; the velocity moves to `SV_Target2`).
- **`VoxelOceanClipShore.ush`:** `VoxelOceanClipStaticLandAt` and `VoxelOceanClipStaticLandBilinear` (S0.z alone, with the basin's sentinel handled).

**VoxelPlanets/Source/VoxelPlanets/Private:**
- **`VoxelOceanSurfacePass.cpp`:**
  - **CVars:** `voxel.Ocean.Cover` (1), `voxel.Ocean.CoverTolerance` (0.002), `CoverToleranceMin` (0.3 m), `CoverToleranceMax` (50 m);
  - the surface parameters' three new fields;
  - `FVoxelOceanCoverParameters` and the shader classes `FVoxelOceanCoverVS`, `FVoxelOceanCoverPS`, `FVoxelOceanRestorePS`;
  - **the mark texture,** bound as the surface's second target (velocity third);
  - **the passes:** the cover pass before the surface draw and the restore pass after it, before `SelfLitCS`. Both run only with the clipmap's static layer and `voxel.Ocean.Cover` 1.

## Checks

- **glslang** (`shader_check.sh … VoxelOceanSurfacePass`, and `VoxelOceanClip`, `VoxelOceanClipStatic` for the shared include) compiles `SurfaceVS`, both `SurfacePS` permutations, `CoverVS`, `CoverPS` and `RestorePS`: fails = 0. A planted error in `CoverPS` is caught, so the new entry points really compile.
- **No struct-valued `?:`** (DXC's HLSL 2021 rule from K2b's fix round), no discard in `SurfacePS`, and every `CoverPS` path writes both outputs or discards.
- **DXC wasn't run** (refused in this session); the editor's compile is the check.
- **The C++ isn't compiled here:** the user's build is the check.

## What to look at in the editor

- **A flat beach or tidal flat from a few hundred metres to a few kilometres,** moving the camera in and out:
  - the waterline should stay put as the terrain's bricks change level;
  - no flicker where water and sand are level;
  - the far waterline as sharp as the near one.
- **`voxel.Ocean.Cover 0`** flips back to the old behaviour to compare.
- **Too much water over a low headland or a pier's foot** at a distance: lower `voxel.Ocean.CoverTolerance` (e.g. 0.001).
- **Bricks still poking through** at a distance: raise it (e.g. 0.004).
- **Known limits:**
  - **objects within the tolerance band** (a piling in shallow water a kilometre off) can be covered there: the push can't tell terrain from objects;
  - **the intersection foam's ring search** (the disc round the pixel) still sees a pushed brick nearby as a contact, so faint foam may ring a coarse brick in the distance;
  - **sea caves** still read the cliff (the 2D ground), so the water inside them is given back as land: that is W9d;
  - **the terrain material's submerged shading** (wet and underwater terrain past the rings) moves to W9c, with the material's far water.
