# Stage P1o: the far sea is a sphere, not its triangles

Owner, 2026-12-25 23:30, after stage P1n: the far view better; at mid range (inside the planet's frame, outside its air) land shows through the sea in round patches, and past a closeness threshold "the sea will pop over the land".

## The problem

- **The far sphere sags.** Above 40 km up (`RingsMaxHeight`; on again under 36) the rings are off and the far sphere draws the whole sea: 128 cells a face, 63 km each at the home planet. A flat cell's middle lies about 190 m under the sphere, and a bed shallower than that stood through it: one round patch a cell. Under 36 km the rings cover it: the pop.
- **Stage P1l never acted from afar.** `SurfaceOrigin.w`, the camera's height, was clamped to 10,000 km: from about two radii up every height formed from it was wrong, and CoverPS discarded every pixel. That answers stage P1n's open question.
- Had it acted, it would have given the patches back as land: it took the water's depth from the sagging triangle. Nearer than about 3,800 km it does not act by design (a pixel under half a bake cell).

## What changed

- The camera's height is not clamped.
- `CoverPS`: past 25 km and nearer than the bake decides alone, a terrain pixel under the sea's level goes back past the most the triangles sag, so the water draws. So does one over the level by no more than a coarse terrain cell's own error where the bake's ground is under the sea.
- `SurfacePS`: the water's depth, its bed's path and its edge's fade are measured from the sphere (the fragment's sag added back).
- `FVoxelOceanRingDrawFrame::FarCellCm`; `SurfaceCoverFar.zw` (the sag's bound, the sea's radius); `SurfaceCoverOn` bit 5. `voxel.Ocean.FarCover 0` turns all of it off.

## Checks

Offline, a model of one far cell over a flat shelf, the share drawn as land from 37 to 100,000 km up: 20 m deep 99% before, 0% now; 100 m 76%, 0%; 170 m 19%, 0%. Neither the shader nor the C++ is compiled here: the build is the check.

## Left

Lakes: a far cell's lake water sags as the sea's does, and a wide shallow lake's bed can still show from above 40 km.

## What to look at in the editor

1. The same place, from 1,000 km down through 40 km: no round patches, no pop of the sea over them.
2. The coasts from 100 to 8,000 km: where the bake takes over (about 3,800 to 7,600 km) no visible change of the coastline.
3. `voxel.Ocean.FarCover 0`: the patches come back.
