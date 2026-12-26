# Stage K2b: the second cave design in the engine

Design: `Design/EditsAndCaves.md`, "Caves, second design (K2)", "K2a as built" and "K2b as built". The look test is `STAGE_K2a_NOTES.md`. The user approved K2a's six recommendations on 2026-10-29 ("yes"):
- the sizes and densities as tested;
- crawls and canyons by relief;
- systems over half the karst;
- valley-wall mouths at 50%;
- wall detail to 2 m, with the material beyond.

K2b puts the field into the engine in place of K1's network.

## What changed

### VoxelPlanets

**Shaders/Private:**
- **`VoxelLandCaves.ush`** is replaced by K2's field (K2a's `Tools/CaveHarness/VoxelLandCaveField.ush`, moved). K1's interface is kept: `FVoxelCaveSample`, `VoxelCaveSampleDF`, `VoxelCaveSkip`, `VoxelCaveDistance`, `VoxelCaveCarve`, the cave bake's words. Three changes against K2a's copy:
  - **New `VoxelCaveBoxMayHold`**, the solid-region test. It reads the cave map's bounds over the texel nodes the box spans: the map is bilinear, so each input's extremes over the box lie at nodes. A box is empty when no node can give karst coverage or a cliff coast, or when it lies wholly below the lowest level's reach.
  - **The sea caves' altitude gate** reaches the tallest one's roof (`VoxelCaveSeaTopM`). K2a's gate clipped the largest by up to 1.6 m.
  - It includes `VoxelLandAccess.ush`, as the land files do.
- **`VoxelLandCaveCarve.ush`**: one path, `VoxelCaveDistance` per sample. The stored path (`VOXEL_CAVE_STORED`) is gone.
- **`VoxelCaveParameters.ush`**: K2's 106 constants.
- **`VoxelTerrestrialMesher.usf`**: `CaveGatherCS` and the lists are gone; the sample pass evaluates the caves itself.
- **`VoxelDensityGPU.usf`, `VoxelDensitySample.ush`**: comments only. The `Brick` argument stays, unused.

**Source/VoxelPlanets:**
- **`VoxelLandCaves.h`**: `FVoxelCaveConstants` holds K2's constants with K2a's defaults (the same names as the shaders and the harness).
- **`VoxelLandCaves.cpp`**:
  - `CaveConstantsFor` turns the settings into constants: every noise and placement lattice is a whole number of cave cells from metres, and the passage noise's warps scale with its wavelength.
  - `CaveBakeKey` is version 2: the bake, N, the sea radius and the land's settings hash without the caves'.
  - `GetCaveParameters` copies the new constants.
- **`VoxelLandSettings.h`**: `FVoxelCaveSettings` is reworked to 47 settings in "Terrestrial|Caves|Map / Levels / Passages / Caverns / Entrances / Sea caves / Meshing / Look". `bEnabled` and the unchanged ones keep their names; settings whose meaning or default changed have new names, so an old saved value can't carry over: `CaveCell`, `TrunkWidening`, `OpenPatchShare`, `SeaCaveChance`, `SeaCaveSize`, `Cover`, `Roughness`, `BeddingLedge`.
- **`VoxelLandGPU.h`**:
  - `FVoxelCaveShaderParameters` holds the new constants;
  - `FVoxelCavePrimGPU`, `FVoxelCaveListHeadGPU` and the slot constants are gone.
- **`VoxelDensityGPU.cpp`**:
  - the gather shader, its parameters and buffers, `FCaveLists` and the brick pass are gone;
  - `AreShadersReady` waits only for the sample pass;
  - `voxel.Caves.GPU` is 0 (none) or 1 (on).
- **`VoxelTerrestrialDensity.cpp`**:
  - **`MakeCaveBake`'s word 0 is the land's real height** at each padded cell's centre (`LandSurfaceAt` with a one-cell footprint), not the bake's. K2a's finding: the bake misses the land's hills and valleys by hundreds of metres. The base, drainage, relief and province are made as before.
  - `SampleRange` evaluates the caves per sample; K1's list cache is gone.
  - The log line lists K2's sizes.
- **`VoxelTerrestrialDensity.h`, `VoxelDensityGPU.h`**: comments.

**Tools/CaveHarness:**
- **`cave2_harness.cpp`** reads the engine's `Shaders/Private/VoxelLandCaves.ush`. A new mode, **`engine`**, checks the engine's entry points (below).
- **`gpu/test_field.hlsl`** includes the engine's `VoxelCaveParameters.ush` and `VoxelLandCaves.ush`.
- **`K2b_results/`**: the runs.
- **Deleted:**
  - `VoxelLandCaveField.ush` (moved to `Shaders/Private`);
  - K1's harness `cave_harness.cpp` (it read K1's network), `K0_results/`, `K1_results/`.

  `K0_looks/` is kept.

### VoxelPlugin (engine)

Nothing changed. `FVoxelMesherSampler::AddBrickPass` and the `Brick` argument of `VoxelMesherSourceDensity` are now unused. They're kept for K3 (`claude/DeadCode.md` §7).

## One deviation from the plan

**The cavern and entrance sites are still re-derived per sample.** K2a planned to resolve them once a brick, in a light pass, and once a cell in the CPU cache. They are about half the in-band cost: CPU 3.7 µs a sample in the band, 1.96 without them, against the land chain's 7–9 µs.

Every sample now runs the same code with no per-brick data, which is the simplest thing to get right on the GPU after K1's crash. It is measured first on the GPU in the editor; K3 adds the brick pass if the profile asks for it (the engine's hook is kept for that).

## Checks

- **The harness against the engine's field** (`cave2_harness n512 512 1e6 engine`, `K2b_results/engine.txt`):
  - the sample from a double-float position (`VoxelCaveSampleDF`, which the CPU density and the GPU use) against the harness's: cells and fractions within 1.6e-5 of a cell, frame within 1.4e-7, distance within 0.002 m;
  - the solid-region test: 2,100 brick-sized boxes (1–32 m footprints) against a 9³ grid each: 41 hold a cave, **0 misses**; 122 culled.
- **Unchanged look** (`K2b_results/checks.txt`): the slope max 1.65, caverns 664 / 40 / 4.7 and entrances 239 per 1,000 km², the cost as K2a: the engine's copy behaves as K2a's.
- **Shaders:** `shader_check.sh` with glslang over `VoxelTerrestrialMesher` and `VoxelDensityGPU`, fails = 0. The scratch rule holds: `test_field.hlsl` has no `OpTypeArray`.
  - **DXC was not run.** Its download worked, but running the downloaded binary was refused in this session. Please run `shader_check.sh` with `DXC` set, or compile in the editor.
- **CPU:** the sampler's block of `VoxelTerrestrialDensity.cpp` with the field compiles as C++ with `-Wall -Wextra -Wshadow -Wfloat-conversion -Wdouble-promotion` and no warnings.
  - The rest of the C++ (UE types) isn't compiled here: the user's build is the check.

## Fix round (2026-10-31)

- **The first build failed on HLSL 2021:** `VoxelCavePartMin` used `?:` on a struct (`FVoxelCavePart`). DXC's HLSL 2021 allows only numeric results, which glslang doesn't check. It is now an `if`.
- No other struct-valued `?:` is left in the field. The scalar-condition, vector-result ones are allowed.

## Round 2 (2026-10-31): openings you can see, wider passages, an entrance finder

The user, after the first build: "Cave complexes are looking better, but there are not enough connections to the surface … i havent found surface connections for the other cave complexes yet", and "the cave tunnels/rooms should be a bit wider, or have some minimal threshold such that the mesh can resolve it".

- **Sinkholes show from far off.** The LOD rule closed the whole sinkhole once its bottom radius (5–7 m) closed: from footprints of about 6 m (a few hundred metres from the camera) none were left. The rule now applies to the funnel's radius at each height. At coarse levels the bottom closes and the funnel stays a pit as wide as the level can carry; the passage below opens as the levels get finer. Openings counted at coarse footprints (`mouths`, `MOUTH_FOOT`, the same windows):

  | Footprint | Before | After |
  |---|---|---|
  | 4 m | 422 | 436 |
  | 8 m | **0** | **395** |
  | 16 m | **0** | **381** |

  Per 1,000 km² of cave system, nearly all sinkholes. The slope keeps its bound: the radius' slope is halved where the rule acts.
- **Wider passages, and a floor on every size.**
  - `PassageHalfWidth` goes from 3.5 to 4.5 m (9 m across).
  - New `MinimumHalfWidth` = 2.5 m (`CaveMinHalfM`): no passage is narrower, a crawl's half-height is at least 0.8 of it, a canyon slot's half-width at least 0.6. So the finest level (1 m cells) resolves everything, before the two-cell rule closes sizes at coarser levels.
  - Where the map fades a level or the coverage out, passages now keep their width and taper only over the fade's last third (they no longer thin over kilometres).
  - Small caverns: radius 9 to 12 m.
- **`voxel.Caves.Entrances [radius km, 5] [seconds, 60]`** (new, `VoxelCaveDebug.cpp`; `FVoxelTerrestrialDensity::FindCaveEntrances`, `CaveDistanceAt`):
  - finds the ramps and sinkholes around the camera and tests where each opens at the land (a sinkhole at its axis or around it, a ramp along its heading);
  - logs the nearest twelve and draws 500 m beacons for the time given: **green** sinkholes, **cyan** ramps, **orange** ones that don't open at the land;
  - mouths in valley walls and sea caves aren't listed.
- **Measures after the change** (`K2b_results/round2.txt`):
  - slope max 1.67;
  - openings at the finest footprint 1,158 per 1,000 km² of system (the wider passages meet more valley walls);
  - reach 93.6%, 95.2%, 90.9%;
  - caverns 668 / 40.5 / 4.7 per 1,000 km²;
  - the cost in the band 3.9 µs;
  - bricks +5.9% (camera above a valley) and +13.7% (inside a large cavern); with surface +19.7% and +23.3%.
- **Checks:** glslang over the mesher and the density check, fails = 0. The scratch test has no `OpTypeArray`. The CPU sampler block compiles warning-free with `FindCaveEntrances`' calls. The new C++ (the command, the finder) isn't compiled here.

## What to look at in the editor

- **The log:**
  - `[VoxelLand] Caves: … cells of … m a bake cell, up to 3 levels 40 m apart; karst above province …; passages every 320 m, 4.5 m half-wide; caverns r 12 / 28 / 80 m; entrances per 1024 m; …`
  - `[VoxelLand] Cave bake for bake …: … cells in … s`. This now samples the land chain once a padded cell (a one-cell footprint), so it takes longer than K1's. Please note the time: if it's long, it can move to the GPU, the way the ocean's shore field samples the terrain.
- **Finding caves:**
  - They're in karst (the top quarter of the land by province) with some relief, in systems about 3 km across covering half of it.
  - From above, look for sinkholes (funnels about 25–60 m across), and for mouths in valley walls where a valley cuts the levels.
  - The levels sit 40–140 m under the land.
  - Wireframe shows the passages when the bricks near the camera are fine enough: caves close at coarse levels and are meshed near the camera.
- **To find entrances:** `voxel.Caves.Entrances` (above).
- **To compare quickly:** `voxel.Caves.GPU 0` removes them from the GPU mesher. Collision keeps them.
- **The settings:** under "Terrestrial|Caves". A change rebuilds the density, not the bake.

## Next

- **K2c:**
  - sea-cave water in the ocean's masks (the shore field and the coastal field see the cliff, not the cave);
  - the material's underground output, so the cave rock gets the hand-scale roughness the 1 m lattice can't carry;
  - the land surface cache's entrance flags;
  - a beach-against-cliff test for the sea caves (one land sample inland).
- **K3:** GPU profiling; the sites per brick if needed; brick counts underground; collision.
