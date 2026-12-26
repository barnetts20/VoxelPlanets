# Stage K2a: caves, second design, the look test

Design: `Design/EditsAndCaves.md`, "Caves, second design (K2)" and "K2a as built", which also has the decisions for the user. K1's notes are `STAGE_K1_NOTES.md`. **No engine file changed**: the engine still runs K1's network until K2b.

## What changed

All in `VoxelPlanets/Tools/CaveHarness/`:

- **`VoxelLandCaveField.ush`** (new): the second design's field in the shared HLSL/C++ subset (no out parameters, no swizzles, `f` literals).
  - It keeps K1's interface: `FVoxelCaveSample`, `VoxelCaveSampleDF`, `VoxelCaveSkip`, `VoxelCaveDistance`, `VoxelCaveCarve`, the 8 B cave bake words, `VoxelCaveTexelAt` / `VoxelCavePackWord` / `VoxelCaveFaceOf`.
  - `VoxelCaveDistance` returns `FVoxelCaveResult { Distance, Kind, Stage, Open }`. The kinds are 1 tube, 2 crawl, 3 canyon, 4 connector, 5–7 caverns S/M/L, 8 sinkhole, 9 ramp, 10 sea.
  - The parts: the cave map, levels, passages, sections, connectors, the three cavern tiers, entrances, mouths, sea caves, detail. The file header has the model.
- **`cave2_harness.cpp`** (new): the harness. It includes `../LandGullyHarness/gully_harness.cpp` (the planet and the full land chain) and declares every `Cave*` input with its default. Each input can be set from the environment by its name, and the cell counts derive from metres. `SetupCaves` builds the cave bake from the land at texel centres (`CAVE_BAKE_ONLY=1` reverts to the bake's heights).
- **`gpu/test_field.hlsl`** (new): a compute entry point over the field, for the glslang scratch check (it declares every `Cave*` input).
- **`K2a_looks/`**: the images. **`K2a_results/`**: the runs' output.
- K1's harness (`cave_harness.cpp`, which reads the engine's `VoxelLandCaves.ush`) is unchanged. It goes with K1's network in K2b.

## Build and run

```
cd VoxelPlanets/Tools/CaveHarness
g++ -O2 -std=c++20 -ffp-contract=off -pthread $(tr -d '\r' < ../include_flags.sh | bash -s -- <tree>) -I. cave2_harness.cpp -o cave2_harness
cave2_harness n512 512 1e6 <mode>     # in the folder with K0's n512_*.f32 (solve_harness 512 n512 dump 1e6)
```

## Modes

| Mode | What it does |
|---|---|
| `info` | The lattice, the parameters, the map's coverage and relief percentiles, the sites |
| `map` | The cave map around the valley sites |
| `views` | Sections, plan views per level and all levels, and ray-marched views: each section, each cavern tier, ramp, sinkhole, sea cave. `VIEWS=sec,plan,surface,pass,cavern,entrance,sea` picks a subset |
| `sites` | Caverns per tier and entrances per kind per 1,000 km² (the cell sites enumerated) |
| `mouths` | Surface openings per 1,000 km² over three 5 km windows on cave systems, by kind |
| `reach` | The share of cave volume reachable from the surface: a lazy 1 m flood (`REACH_WIDTH`, `REACH_VOXEL`, `REACH_COLUMNS`, `REACH_SITES`) |
| `slope` | The cave distance's and the carved density's gradient near walls, by kind |
| `cost` | CPU µs a sample: the land chain, and the cave term above, below, in the band and near walls, with and without the sites |
| `bricks` | The brick tree's descent (K0's): camera above a valley and inside a large cavern |

`views`, `mouths` and `reach` centre their windows on a cave system: the mass of the system mask and coverage within ~1.2 km where the levels lie under the land. A single point's score saturates, so it picked a system's edge or a valley floor above the levels.

## Checks

- **Slope:** max 1.65 near walls (99.9% 1.51; detail off 1.45). Two fixes during the stage:
  - the sinkhole's shaft switched its slope factor, so the distance jumped (3.6);
  - the valley-wall incision over 60 m gave 3.8 on steep walls; it is now spread over 140 m.
- **Sea caves:** their thin-roof rule closed them fully, sealing every mouth at the cliff face. They now narrow by at most 1.6 m there, and `march_sea` shows the mouth at the waterline. A beach can't be told from a cliff from one column (K2b: one land sample inland).
- **Cost (CPU, one thread):**
  - in the band, 3.6 µs against the land chain's 7.4 µs (1.95 without the cavern and entrance sites);
  - outside the band, 0.15 µs;
  - near walls, 6.8 µs.
- **Reach:** 93.3%, 95.4% and 91.2% of the cave volume is reachable from the surface, over 3 km windows on three systems.
- **Openings:** 804 per 1,000 km² of cave system (449 with the valley-wall mouths off). **Sites:** caverns 664, 40 and 4.7 per 1,000 km²; entrances 239 (22 ramps, 1,237 sinkholes).
- **Bricks:**
  - camera above a valley: +5.7% wanted, +16.6% with surface;
  - camera inside a large cavern: +13.4% and +15.5%.
- **GPU scratch:** glslang (`glslangValidator -D -V -S comp -e TestCS`) over a test entry point that includes the field compiles with no `OpTypeArray`.
- **Not checked here:** DXC, the GPU cost, the engine build. Nothing in the engine uses the field yet.

## What K2b needs (details in the design's "For K2b")

- The field into `Shaders/Private` in place of `VoxelLandCaves.ush`. K1's network, gather pass and lists removed (`claude/DeadCode.md` §7).
- **The cave bake's height from the real land:** sample the GPU terrain at the cave texel centres at load, as the ocean's shore field does. The bake misses the land's hills and valleys by hundreds of metres; that put levels in the air and caverns in hillsides.
- Cavern and entrance sites resolved per brick (a light pass) and per cell (the CPU cache): about half the in-band cost.
- `FVoxelCaveSettings` reworked to the K2 parameters, keeping `bEnabled`.
