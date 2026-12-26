# Stage P1q: the coast from afar is the bake's, from where the mesh is coarser

Owner, 2026-12-25 23:42, after stage P1o: "substantially better but still not perfect"; above the planet, outside its frame, as it moves on its orbit "the coastlines vary by a minor amount over time in a pulsing pattern", more or less land showing at different distances. Eight screenshots: a row of flat-sided islets that come, go and change shape.

## The problem

- The terrain mesh decided the coast out to 3,800-7,600 km (stage P1l went by the pixel's footprint). Its cells are 1/40 to 1/20 of their distance, so from about 160-320 km they are coarser than the land bake's (7.9 km at the home planet). A ridge near the sea's level is cut differently at every detail level and blend, and the distance changes all the time from outside the planet's frame.
- **Stage P1l read the bake at the wrong point.** The terrain reads it at the sampling warp's point; the far coverage read it unwarped, so its coast lay up to the warp's reach beside the land's.
- Ruled out, by reading: the sea a frame behind the land. Both hang from the planet's root and tick after it is placed.

## What changed (`VoxelOceanSurfacePass.usf`, `.cpp`)

- `VoxelOceanFarCoverWeight` goes by the distance: `voxel.Ocean.FarCoverDistance` (20 bake cells; all of it from 40: about 160 to 320 km). It replaces `voxel.Ocean.FarCoverCells`.
- `VoxelOceanFarGroundAt` reads the bake through the warp.
- One rule, `VoxelOceanFarGround`, asked by `CoverPS` and `SurfacePS` at the same terrain point: the mesh's height near, the bake's far, blended between. It replaces P1o's mesh tolerance and P1l's blend into W9a's truth.
- A lake's water keeps the mesh's edge.

## Checks

By script: braces, the functions' order, line endings. Neither the shader nor the C++ is compiled here.

## What to look at in the editor

1. The islets again, from outside the planet's frame, a minute or two at rest and then moving in: the coast holds still on the planet from 320 km out.
2. 320 down to 160 km: the coast eases once from the bake's to the mesh's. If that shows, `voxel.Ocean.FarCoverDistance` 10 or 40.
3. The coast against the land's own colours (`voxel.Debug.LandView 19`): the rivers' mouths meet the sea.
4. `stat gpu` from orbit: the cover pass reads the warp and the bake at every far terrain pixel.
