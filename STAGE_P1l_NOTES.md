# Stage P1l: one sea surface from afar

Owner, 2026-11-21 09:33 (Unified Universe): "Distant planet mesh view can also get some z fighting, so we need to address the distance planet view holistically." The z-fighting: "Coasts and lowlands flicker". Owner's approval for this stage: "Both, staged (Recommended)" (Unified Universe D-308): this fix now, then a far-planet level of detail.

## The problem

The ocean draws its rings and far sphere in its own pass against the scene's depth (`CF_DepthNearOrEqual`), after the terrain. Since stage WM3 `voxel.Ocean.Cover` is 0 by default (W9a's clipmap texels showed as squares in the coast's water), so where the sea shows is decided by the terrain mesh's depth against the water's alone. From a few planet radii out:

- a coarse brick's chord stands kilometres off the true ground (its cells are 1/40-1/80 of its distance), and the ocean's far sphere sags under its own sphere by a different amount;
- the depths and the camera-relative vertex positions hold metres at best at 10^9-10^10 cm.

So at coasts and lowlands the two surfaces trade places as either wins: flicker. W9a's truth could not help there even switched on: the clipmap covers 60 degrees from the camera's nadir (from orbit the disc reaches 70-85 degrees), and its tolerance stops at 50 m.

## What changed

**From afar the land bake decides** (`VoxelOceanSurfacePass.usf`: `VoxelOceanFarCoverWeight`, `VoxelOceanFarGroundAt`, `VoxelOceanCoverTruthAt` wrapping W9a's `VoxelOceanCoverTruthNear`).

- Where a pixel's footprint spans `voxel.Ocean.FarCoverCells` (0.5) bake cells or more, the coverage truth is the bake's ground along the pixel's direction (`VoxelLandBakeSampleDF`, as `VoxelOceanLakeAtDirection` reads the lakes), fully from twice that, blended with W9a's near truth where that is on.
- The tolerance there is `voxel.Ocean.FarCoverTolerance` (0.02) of the distance, uncapped: a coarse brick's error grows with its distance.
- `CoverPS` pushes a terrain pixel the bake says is sea back past the water by that tolerance (a centimetre push is lost in a float at a planet's distance); `SurfacePS` gives back what is behind where the bake says land (W9a's own rules), and `RestorePS` puts the depth back. So a coast is where the bake puts it from any distance, and no depth decides it.
- The cover passes run for the far coverage alone (`bCoverPasses`), with W9a's near truth still behind `voxel.Ocean.Cover`. Their parameters gain the land (`Density`), the planet's centre and `SurfaceCoverFar`.
- The terrestrial generator only (LandMode 1); the noise surface keeps the depths. `voxel.Ocean.FarCover 0`: as before.

**Why the bake:** it is planet-wide and smooth (its B-spline: no texels to show as squares), and it is the land's own coarse shape. It has no detail layers, so near a coast it can differ from the mesh by a cell's detail; at footprints of half a cell and more that is under a pixel.

## Files

- `Shaders/Private/VoxelOceanSurfacePass.usf`: `SurfaceCoverFar`; the far weight, ground and truth; the far tolerance in `VoxelOceanCoverTolerance`; `CoverPS`'s far push; a header paragraph.
- `Source/VoxelPlanets/Private/VoxelOceanSurfacePass.cpp`: `voxel.Ocean.FarCover`, `FarCoverTolerance`, `FarCoverCells`; `SurfaceCoverFar` in the surface's and the cover's parameters; the cover's `SurfaceCenter` and `Density`; `bFarCover`, `bCoverPasses`; `SurfaceCoverOn` bit 4.

## Checks

No shader compiler here (DXC refused, no glslang): the editor's compile is the check. The new functions' declaration order was checked against the pass's include order by script. The C++ isn't compiled here: the build is the check.

## What to look at in the editor

1. From 3-50 planet radii (Unified Universe: fly out from the home planet): coasts and lowlands steady, no flicker between land and sea as you move or turn. `voxel.Ocean.FarCover 0` brings the flicker back for comparison.
2. Fly in from orbit to a coast: no visible line where the bake hands over to the depths (at half a bake cell per pixel); `voxel.Ocean.DebugCover 1` shows the decision (blue where there is no truth: near, with W9a off).
3. Too much sea over low land far off: lower `voxel.Ocean.FarCoverTolerance` (0.01). Bricks still poking through the sea: raise it (0.04).
4. `stat gpu`: the surface pass from orbit (one bake sample per sea pixel past half a cell, and CoverPS full screen).
