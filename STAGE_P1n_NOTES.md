# Stage P1n: the terrain from afar no coarser than the sea is deep

Owner, 2026-12-25 23:16 (Unified Universe, five screenshots flying in): the far planet white with round holes; 23:18: "i turned the atmosphere off from a distance and they are still there so its in the mesh geometry actually".

## The problem

The round holes were taken for cloud (CloudAtmosphere RS3, RS5). They are the sea, seen where the terrain mesh does not stand over it.

- **Dual contouring overshoots a sphere.** A cell's vertex is where the ground's tangent planes at its edges meet, which on a sphere is over the ground, by up to a third of cell^2 / radius. The planes touch the ground at the edges' crossings: there the mesh is at the ground, the sea stands over it, and a round hole shows, one a crossing, in the lattice's rows.
- **The cells grow with the distance alone.** Measured on a sphere of 5,142 km: 1,200 km cells stand up to 72 km over it, 400 km cells 9.7 km, 200 km cells 2.4 km, 50 km cells 0.17 km. The sea is about 4 km deep.
- **The morph made it 16 times worse.** Past its level's band a vertex is fully blended to its grandparent's, two levels (four times the cell) coarser. The coarsest leaves are all past it.
- The far terrain read white because its debug view colours by height, and it stood tens of km up.

## What changed (VoxelPlugin)

- `voxel.Render.CoarsestLeafCells` (256): no brick the camera can see over the horizon is coarser than the level with that many cells across the lattice's root (`FVoxelBrickTerrainSettings::CoarsestLeafLevel`; `FTree::FindSeenDistance`, `VisitChunk`). At Earth's size about 42 km cells: about 0.1 km over the ground at most. 0: as before. Read when a terrain is built.
- Near the ground nothing changes: where the split rule alone is that fine out to the horizon, the tree is exactly the split rule's.
- The tree is balanced explicitly while the limit acts (it ends at the horizon, beside coarser leaves).
- No vertex blends toward a level coarser than that one (`VoxelMorph.ush`): it would be drawn as 170 km cells. The limit goes by the vertex's level, not the page's: a page holds copies of its coarser neighbours' vertices, and they must move as the neighbour's do, or the seam opens. It travels in custom primitive data 0 (level + 64 (limit + 1)), so the material's wiring is as it was.

`VoxelMorph.ush` changed: the terrain and ocean materials that include it recompile once.

## Checks

Offline, a model of the tree on a sphere (counts with the limit / without): on the ground 4,556 / 4,556 bricks; at 1.5 radii up 552 / 70; at 5 radii 665 / 8; at 50 radii 751 / 1. Every seen brick at 42 km cells or finer from every height. The heights from a QEF as the mesher's. The C++ isn't compiled here: the build is the check.

## What to look at in the editor

1. Fly out from the home planet to 50 radii and back: the same coasts all the way, no white shell, no round holes, a round outline.
2. The coast's edge from 3-20 radii: a small lattice pattern along flat shores would be the 0.1 km left; `voxel.Render.CoarsestLeafCells 512` before the planet is built (a quarter of the error, about 2,600 bricks).
3. `stat unit` from orbit against before; the spawn from afar meshes more bricks (about 750, not 1).
4. `voxel.Ocean.FarCover 0` / `1` from orbit: stage P1l should have pushed the terrain under the sea and the screenshots show it did not. If the two look the same, it is not acting: `voxel.Ocean.DebugCover 1` for a screenshot.

(Item 4 answered by stage P1o: the camera height it used was clamped to 10,000 km.)
