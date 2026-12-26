// The water map's look test (WM0, Design/WaterMap.md): the fine coastline (where the coast surface,
// the whole land chain, detail included, at a fixed coastal band-limit F_c, crosses a body's level)
// and the terrain shaped to cross that level exactly there (VoxelLandWaterShape.ush, the draft of
// WM2's layer), on the gully harness's planets (its Load: a dumped bake with the full land chain).
//
// g++ -O2 -std=c++20 -ffp-contract=off -pthread $(<VoxelPlanets>/Tools/include_flags.sh) -I. water_harness.cpp -o water_harness
//
// water_harness Tag N RadiusM Mode   (Tag_*.f32 from `solve_harness N Tag dump RadiusM`; the caves'
// planet: `solve_harness 512 n512 dump 1e6`). Modes:
//   sites   the coast sites by class (sea low, sea cliff, sea flat, lake shallow, lake deep, lake
//           outlet), each centred on a crossing of the coastline
//   views   per site a sheet (Tag_water_<class><k>.ppm): the terrain as a mesh of each detail level
//           (cells 2, 16, 64, 256 m; the samples bilinear between them) with the water where it
//           shows, today's (top: the water drawn where it stands over the mesh) against the
//           shaped (bottom: the water where the map has it, over the shaped mesh); the map's
//           coastline in red on both; and a section across the shore (Tag_water_<class><k>_sec.ppm)
//   lod     along lines across the shore at every site: where each detail level's mesh crosses the
//           water's level against the reference (today: its own finest; shaped: the map's
//           coastline), the films (water under 10 cm deep within 300 m of the shore), the slope
//   cost    CPU time per sample: today's chain, the shaped (the coast surface's second evaluation
//           and the shaping), in the coastal band and outside it (gated)
//   probe   a section's numbers at one site (PROBE_SITE, PROBE_V m across, PROBE_STEP m)
// The knobs from the environment (WM0's values as defaults): FC (m, F_c, 20), GATE (m, 60),
// BEACH_K (0.3), CLIFF_RELIEF (m, 150), CLIFF_SLOPE (0.15), MIN_SLOPE (0.01), BAND (m, 250),
// CLIFF_BAND (m, 40), WATER_K (1), CLAMP (m, 60), GMIN (0.004); the shelf: SHELF_LAKE (0.03),
// SHELF_LAKE_CAP (m, 8), SHELF_SEA (0.005), SHELF_SEA_CAP (m, 8); MAP (0: WM0's stand-in body, a
// kept lake within a cell else the sea; 1: WM1's map, VoxelLandWaterMap.h); SITES (per class, 2),
// WIDTH (m, 1600), PX (400), LINES (24).
#include <map>
#include <cstdlib>
#define main gully_main
#include "../LandGullyHarness/gully_harness.cpp"
#undef main

namespace VoxelShader
{
#include "VoxelLandWaterShape.ush"
    // WM1: the plugin's coarse water map (MAP=1).
    struct FWaterMapHost
    {
        const uint32_t* LandWaterMap = nullptr;
        const float* LandWaterLevel = nullptr;
#include "VoxelLandWaterMap.ush"
    };
}
#include "VoxelLandWaterMap.h"

static double Env(const char* Name, double Default) { const char* V = getenv(Name); return V ? atof(V) : Default; }

static FVoxelLandWaterStyleKnobs GKnobs;
static double GFcM = 20.0;
// The gate: a sample whose own surface stands further than this from the body's level (m) skips
// the coast surface (it can't be in the band: the coast surface differs from the sample's by its
// finer octaves and the detail, far less).
static double GGateM = 60.0;
// The shelf's slopes (m/m) and caps (m).
static double GShelfLake = 0.03, GShelfLakeCap = 8.0, GShelfSea = 0.005, GShelfSeaCap = 8.0;

// ---------------------------------------------------------------------------------------------
// The coarse map's distance (WM1 makes it in the bake by jump flooding over the cube sphere; here
// per face, by a 3-4 chamfer, the faces' edges not joined: the sites keep 8 cells from them)
// ---------------------------------------------------------------------------------------------

struct FCoarseMap
{
    std::vector<float> LakeIn;   // per padded cell: m inside the lakes' cells from their boundary (0 outside)
    std::vector<float> SeaIn;    // the same for the sea's cells (WM0: under 0 and not a lake)
};
static FCoarseMap GMap;
// WM1 (MAP=1): the body, its level and the distance from the plugin's map (VoxelLandWaterMap.h)
// instead of WM0's stand-in (a kept lake within a cell, else the sea everywhere).
static bool GEngineMap = false;
static std::vector<uint32_t> GWaterMap;
static std::vector<float> GWaterLevels;
static VoxelShader::FWaterMapHost GWaterHost;

static void Chamfer(const FPlanet& P, const std::vector<char>& Water, std::vector<float>& Out)
{
    const int Side = P.Side(), N = P.N;
    Out.assign(P.Height.size(), 0.0f);
    const float Inf = 1e9f, A = 1.0f, B = 1.41421356f;
    for (int f = 0; f < 6; f++)
    {
        std::vector<float> D(N * N);
        auto C = [&](int i, int j) { return f * Side * Side + (j + P.Pad) * Side + i + P.Pad; };
        for (int j = 0; j < N; j++) for (int i = 0; i < N; i++) D[j * N + i] = Water[C(i, j)] ? Inf : 0.0f;
        auto At = [&](int i, int j) { return (i < 0 || j < 0 || i >= N || j >= N) ? Inf : D[j * N + i]; };
        for (int j = 0; j < N; j++)
            for (int i = 0; i < N; i++)
            {
                float& V = D[j * N + i];
                if (V == 0.0f) continue;
                V = std::min({ V, At(i - 1, j) + A, At(i, j - 1) + A, At(i - 1, j - 1) + B, At(i + 1, j - 1) + B });
            }
        for (int j = N - 1; j >= 0; j--)
            for (int i = N - 1; i >= 0; i--)
            {
                float& V = D[j * N + i];
                if (V == 0.0f) continue;
                V = std::min({ V, At(i + 1, j) + A, At(i, j + 1) + A, At(i + 1, j + 1) + B, At(i - 1, j + 1) + B });
            }
        // To the boundary (half a cell short of the nearest dry cell's centre), in m.
        for (int j = 0; j < N; j++) for (int i = 0; i < N; i++)
            Out[C(i, j)] = D[j * N + i] >= Inf ? 0.0f : (float)(std::max(D[j * N + i] - 0.5f, 0.0f) * P.Cell * 0.01);
    }
}

static void BuildCoarseMap(const FPlanet& P)
{
    std::vector<char> Lake(P.Height.size()), Sea(P.Height.size());
    for (size_t c = 0; c < P.Height.size(); c++)
    {
        Lake[c] = P.WaterF[c] > -1e30f;
        Sea[c] = !Lake[c] && P.Height[c] < 0.0f;
    }
    Chamfer(P, Lake, GMap.LakeIn);
    Chamfer(P, Sea, GMap.SeaIn);
    if (!GEngineMap) return;
    // The sea bit and the kept lakes as the bake has them (watermap_check.cpp's way).
    const uint16_t SeaBit = 1u << 11;
    std::vector<uint16_t> Attr(P.Height.size(), 0);
    VoxelLandSea::Mark(P.N, P.Pad, P.Height.data(), Attr.data(), SeaBit, 0.02, 3, P.WaterF.data(), 3.0f);
    std::vector<uint32_t> LakeCells;
    std::vector<float> LakeLevels;
    std::vector<unsigned char> Taken(P.Height.size(), 0);
    const int Side = P.Side();
    for (size_t c = 0; c < P.Height.size(); c++)
    {
        const int J = int(c / Side % Side) - P.Pad, I = int(c % Side) - P.Pad;
        if (I < 0 || I >= P.N || J < 0 || J >= P.N || !(P.WaterF[c] > -1e30f) || Taken[c]) continue;
        std::vector<unsigned char> One;
        VoxelLandSea::FloodLakes(P.N, P.Pad, P.WaterF.data(), { int(c) }, One);
        for (size_t k = 0; k < One.size(); k++) if (One[k]) Taken[k] = 1;
        LakeCells.push_back(uint32_t(c));
        LakeLevels.push_back(P.WaterF[c]);
    }
    const VoxelLandWaterMap::FStats St = VoxelLandWaterMap::Build(P.N, P.Pad, P.Height.data(), Attr.data(), SeaBit, P.WaterF.data(),
        LakeCells.data(), LakeLevels.data(), int(LakeCells.size()), GWaterMap, GWaterLevels);
    GWaterHost.LandWaterMap = GWaterMap.data();
    GWaterHost.LandWaterLevel = GWaterLevels.data();
    printf("WM1 map: %d lakes, %d sea cells, %d lake cells, %d land cells near a body\n", St.Lakes, St.SeaCells, St.LakeCells, St.NearCells);
}

/** A per-cell field bilinear at the bake's frame point Q (any length). */
static float CellField(const FPlanet& P, const std::vector<float>& F, const double Q[3])
{
    int Axis = 0; for (int a = 1; a < 3; a++) if (std::fabs(Q[a]) > std::fabs(Q[Axis])) Axis = a;
    const uint Face = (uint)Axis * 2u + (Q[Axis] < 0.0 ? 1u : 0u);
    const double Den = std::fabs(Q[Axis]);
    const uint UA = VoxelCubeUAxis(Face), VA = VoxelCubeVAxis(Face);
    const double S = std::atan(Q[UA] / Den) * 4.0 / M_PI, T = std::atan(Q[VA] / Den) * 4.0 / M_PI;
    const double X = (S + 1.0) * 0.5 * P.N - 0.5, Y = (T + 1.0) * 0.5 * P.N - 0.5;
    const int I0 = (int)std::floor(X), J0 = (int)std::floor(Y);
    const double Fx = X - I0, Fy = Y - J0;
    const int Side = P.Side();
    auto At = [&](int i, int j) {
        i = std::clamp(i, -P.Pad, P.N + P.Pad - 1); j = std::clamp(j, -P.Pad, P.N + P.Pad - 1);
        return (double)F[Face * Side * Side + (j + P.Pad) * Side + i + P.Pad];
    };
    return (float)((At(I0, J0) * (1 - Fx) + At(I0 + 1, J0) * Fx) * (1 - Fy) + (At(I0, J0 + 1) * (1 - Fx) + At(I0 + 1, J0 + 1) * Fx) * Fy);
}

// ---------------------------------------------------------------------------------------------
// A point near the water: its body, the coast surface, the shaping's inputs
// ---------------------------------------------------------------------------------------------

struct FWarpPoint
{
    double SP[3];
    double Q[3];
    float3 DW[3];
};

static FWarpPoint WarpOf(const FPlanet& P, const double D[3])
{
    FWarpPoint W;
    for (int a = 0; a < 3; a++) W.SP[a] = D[a] * P.SeaRadius;
    for (int a = 0; a < 3; a++)
    {
        double G[3];
        W.Q[a] = W.SP[a] + Evaluate(P.W[a], W.SP, 0.0, G) * P.WarpAmp;
        W.DW[a] = float3((float)(G[0] * P.WarpAmp), (float)(G[1] * P.WarpAmp), (float)(G[2] * P.WarpAmp));
    }
    return W;
}

/** The land surface (m about sea level) without the detail, its slope and the river carve's water,
 *  at Footprint (cm), by sampler S. */
struct FSurfaceAt
{
    double Surface;
    double Bake;
    float DetailScale;
    float G;
    bool bRiverWater;
    float RiverLevel;
};

static FSurfaceAt SurfaceOf(const FPlanet& P, const FSampler& S, const FWarpPoint& W, double Footprint, bool bGradient)
{
    const auto L = const_cast<FSampler&>(S).VoxelLandSurfaceDF(DF(W.SP[0]), DF(W.SP[1]), DF(W.SP[2]), DF(W.Q[0]), DF(W.Q[1]), DF(W.Q[2]), W.DW[0], W.DW[1], W.DW[2],
        (float)std::max(Footprint, P.Finest), bGradient);
    FSurfaceAt O;
    O.Bake = L.Bake;
    O.Surface = (double)L.Bake + L.Hills + L.Peaks + L.Gully + L.Carve;
    O.DetailScale = L.DetailScale;
    O.G = 0.0f;
    if (bGradient)
    {
        const float3 G = (L.BakeGradient + L.HillGradient + L.PeakGradient) * L.CarveScale + L.CarveGradient;
        O.G = length(G);
    }
    O.bRiverWater = L.River.WaterKind == VOXEL_LAND_WATER_RIVER;
    O.RiverLevel = L.River.WaterLevel;
    return O;
}

/** The detail layer's height (m) at a sample, as Terms adds it. */
static double DetailOf(const FPlanet& P, const FSampler& S, const FWarpPoint& W, double Footprint, double Bake, float DetailScale)
{
    const float Wd = lerp(0.25f, 1.0f, smoothstep(-50.0f, 50.0f, (float)Bake));
    const double Dd = (double)const_cast<FSampler&>(S).VoxelLandDetailDF(DF(W.SP[0]), DF(W.SP[1]), DF(W.SP[2]), (float)std::max(Footprint, P.Finest), false).Unit;
    return Dd * (double)((float)P.DetailAmp * Wd * DetailScale) * 0.01;
}

struct FCoast
{
    double L = 0.0;          // the body's level (m)
    bool bLake = false;
    bool bRiver = false;     // a river's own water (its level over the body's): not the body's
    bool bNone = false;      // MAP=1: no body within the map's reach (dry, unshaped)
    double Sc = 0.0;         // the coast surface (m)
    float G = 0.0f;
    float E = 0.0f;
    float D = 0.0f;
    float Relief = 0.0f;
    float Profile = 0.0f;    // the shelf's lowering here (m): every height near the body less it
    FVoxelLandWaterStyle Style;
    bool bWater() const { return !bNone && !bRiver && E < 0.0f; }
};

/** The body at a point (WM0: a kept lake where its weight is over 0, else the sea) and the fine
 *  coastline's inputs there. */
static FCoast CoastOf(const FPlanet& P, const FSampler& SNoBench, const FWarpPoint& W)
{
    FCoast C;
    float In = 0.0f;
    if (GEngineMap)
    {
        const auto M = GWaterHost.VoxelLandWaterMapAt(float3((float)W.Q[0], (float)W.Q[1], (float)W.Q[2]), (uint)P.N, (uint)P.Pad, (float)(P.SeaRadius * 0.01));
        // A body's water only over its cells' footprint (Inside > 0: WM0's "the lake's weight over
        // 0"); the land nearer the body than anything else, outside it, is no body's here (WM2
        // keeps the shaping and the water off it: an outlet valley lower than the lake, and a basin
        // below sea level a little way from the sea, stay dry).
        C.bLake = M.Body >= 2u;
        C.bNone = M.Body == 0u || (C.bLake ? !(M.Inside > 0.0f) : !(M.Distance > -2.0f * (float)(P.Cell * 0.01)));
        C.L = C.bNone ? 0.0 : M.Level;
        In = M.Inside;
    }
    else
    {
        const auto Lake = const_cast<FSampler&>(SNoBench).VoxelLandLakeAt(DF(W.Q[0]), DF(W.Q[1]), DF(W.Q[2]), false);
        C.bLake = Lake.Weight > 0.0f;
        C.L = C.bLake ? Lake.Level : 0.0;
        In = CellField(P, C.bLake ? GMap.LakeIn : GMap.SeaIn, W.Q);
    }
    // The shelf: inside the body's cells, the surface lowered by its slope times the distance in,
    // to its cap (lakes: their beds come out of the bake at their level where the solve filled
    // them, and rivers' floors through them lie at it).
    C.Profile = C.bLake ? std::min((float)GShelfLakeCap, (float)GShelfLake * In) : std::min((float)GShelfSeaCap, (float)GShelfSea * In);
    // (The detail layer included: from 20 km down it carries much of the relief near a coast.)
    const FSurfaceAt S = SurfaceOf(P, SNoBench, W, GFcM * 100.0, true);
    C.Sc = S.Surface + DetailOf(P, SNoBench, W, GFcM * 100.0, S.Bake, S.DetailScale) - C.Profile;
    C.G = S.G;
    C.bRiver = S.bRiverWater && S.RiverLevel > C.L + 0.5f;
    C.E = (float)(C.Sc - C.L);
    C.D = VoxelLandWaterDistance(C.E, C.G, GKnobs.GMin);
    C.Relief = const_cast<FSampler&>(SNoBench).VoxelLandBakeSampleDF(DF(W.Q[0]), DF(W.Q[1]), DF(W.Q[2]), true).Relief;
    C.Style = VoxelLandWaterStyleOf(GKnobs, C.Relief, C.G);
    return C;
}

/** Today's height at a sample (the whole chain, the lakes' bench as it is). */
static double HeightToday(const FPlanet& P, const FWarpPoint& W, double Footprint)
{
    const FSurfaceAt S = SurfaceOf(P, P.S, W, Footprint, false);
    return S.Surface + DetailOf(P, P.S, W, Footprint, S.Bake, S.DetailScale);
}

/** The shaped height at a sample (the bench off, the shaping on the whole chain). */
static double HeightShaped(const FPlanet& P, const FSampler& SNoBench, const FWarpPoint& W, double Footprint, const FCoast& C)
{
    const FSurfaceAt S = SurfaceOf(P, SNoBench, W, Footprint, false);
    const double H = S.Surface + DetailOf(P, SNoBench, W, Footprint, S.Bake, S.DetailScale) - C.Profile;
    if (C.bRiver || C.bNone) return H;
    return VoxelLandWaterShape(GKnobs, C.Style, (float)H, (float)C.L, C.E, C.D);
}

/** Today's water at a sample whose height is H: a kept lake's where GetWaterAt finds it (its
 *  weight past half, its level over the ground), else the sea under 0. */
static bool WaterToday(const FPlanet& P, const FWarpPoint& W, double H, double* OutLevel)
{
    const auto Lake = const_cast<FSampler&>(P.S).VoxelLandLakeAt(DF(W.Q[0]), DF(W.Q[1]), DF(W.Q[2]), false);
    if (Lake.Weight >= 0.5f && Lake.Level > H) { *OutLevel = Lake.Level; return true; }
    *OutLevel = 0.0;
    return H < 0.0;
}

// ---------------------------------------------------------------------------------------------
// Sites
// ---------------------------------------------------------------------------------------------

struct FSite
{
    std::string Class;
    double C[3];
    double Along[3];   // across the shore, landward (unit, tangent at C)
};

static void DirOfCell(const FPlanet& P, int c, double Out[3])
{
    const int Side = P.Side();
    const int f = c / (Side * Side), r = c % (Side * Side), j = r / Side - P.Pad, i = r % Side - P.Pad;
    const float3 D = VoxelCubeDirection(f, VoxelCubeCellCentre(i, P.N), VoxelCubeCellCentre(j, P.N));
    Out[0] = D.x; Out[1] = D.y; Out[2] = D.z;
    Normalize(Out);
}

static void Offset(const FPlanet& P, const double C[3], const double E1[3], const double E2[3], double U, double V, double Out[3])
{
    // U, V in m along E1, E2.
    const double Ku = U * 100.0 / P.SeaRadius, Kv = V * 100.0 / P.SeaRadius;
    for (int a = 0; a < 3; a++) Out[a] = C[a] + Ku * E1[a] + Kv * E2[a];
    Normalize(Out);
}

/** Centres a site on the coastline: over a window WidthM wide around C (Step m), the coast
 *  surface's crossing of its body's level nearest the centre; the landward direction there. */
static bool CentreOnCoast(const FPlanet& P, const FSampler& SNB, const double C[3], double WidthM, double StepM, bool bLake, FSite& Out)
{
    double E1[3], E2[3]; Frame(C, E1, E2);
    const int Nn = (int)(WidthM / StepM);
    std::vector<float> E(Nn * Nn);
    std::vector<char> Lk(Nn * Nn), Rv(Nn * Nn);
    ParallelFor(Nn * Nn, [&](int k) {
        const int x = k % Nn, y = k / Nn;
        double D[3]; Offset(P, C, E1, E2, (x - Nn / 2) * StepM, (y - Nn / 2) * StepM, D);
        const FCoast Co = CoastOf(P, SNB, WarpOf(P, D));
        E[k] = Co.E; Lk[k] = Co.bLake; Rv[k] = Co.bRiver;
    });
    double Best = 1e30; int Bx = -1, By = -1, Dx = 0, Dy = 0;
    for (int y = 1; y < Nn - 1; y++)
        for (int x = 1; x < Nn - 1; x++)
        {
            const int k = y * Nn + x;
            if ((bool)Lk[k] != bLake || Rv[k]) continue;
            const int kx = k + 1, ky = k + Nn;
            for (int t = 0; t < 2; t++)
            {
                const int k2 = t == 0 ? kx : ky;
                if ((bool)Lk[k2] != bLake || Rv[k2]) continue;
                if ((E[k] < 0) == (E[k2] < 0)) continue;
                const double R2 = (double)(x - Nn / 2) * (x - Nn / 2) + (double)(y - Nn / 2) * (y - Nn / 2);
                if (R2 < Best)
                {
                    Best = R2; Bx = x; By = y;
                    // Landward: toward the plus side.
                    const double Sg = E[k2] > E[k] ? 1.0 : -1.0;
                    Dx = t == 0 ? (int)Sg : 0; Dy = t == 1 ? (int)Sg : 0;
                }
            }
        }
    if (Bx < 0) return false;
    // The landward direction from the surface's gradient over the neighbours.
    const int k = By * Nn + Bx;
    double Gx = (E[k + 1] - E[k - 1]), Gy = (E[k + Nn] - E[k - Nn]);
    double Gl = std::sqrt(Gx * Gx + Gy * Gy);
    if (Gl <= 1e-6) { Gx = Dx; Gy = Dy; Gl = 1.0; }
    Offset(P, C, E1, E2, (Bx - Nn / 2) * StepM, (By - Nn / 2) * StepM, Out.C);
    double F1[3], F2[3]; Frame(Out.C, F1, F2);
    // E1/E2 at the new centre are close to the old ones for these windows.
    for (int a = 0; a < 3; a++) Out.Along[a] = (Gx * F1[a] + Gy * F2[a]) / Gl;
    return true;
}

static std::vector<FSite> FindSites(const FPlanet& P, const FSampler& SNB, int PerClass)
{
    const int Side = P.Side();
    struct FCand { int c; float Score; };
    std::map<std::string, std::vector<int>> Cands;
    auto H = [&](int c) { return P.Height[c]; };
    for (int f = 0; f < 6; f++)
        for (int j = 8; j < P.N - 8; j++)
            for (int i = 8; i < P.N - 8; i++)
            {
                const int c = f * Side * Side + (j + P.Pad) * Side + i + P.Pad;
                const bool bLake = P.WaterF[c] > -1e30f;
                const float Relief = VoxelLandRelief::Decode(P.Relief[c]);
                const int Nb[4] = { c + 1, c - 1, c + Side, c - Side };
                if (bLake)
                {
                    bool bEdge = false;
                    for (int n : Nb) bEdge |= !(P.WaterF[n] > -1e30f);
                    if (!bEdge) continue;
                    const float Depth = P.WaterF[c] - H(c);
                    if (Depth < 4.0f) Cands["lakeshallow"].push_back(c);
                    else if (Depth > 25.0f) Cands["lakedeep"].push_back(c);
                    // An outlet: a lake cell whose receiver is outside the lake.
                    if (!P.Rec.empty() && P.Rec[c] < P.Height.size() && !(P.WaterF[P.Rec[c]] > -1e30f)) Cands["lakeoutlet"].push_back(c);
                    continue;
                }
                bool bCross = false;
                for (int n : Nb) bCross |= (H(n) < 0) != (H(c) < 0) && !(P.WaterF[n] > -1e30f);
                if (!bCross || H(c) < -30 || H(c) > 30) continue;
                if (Relief > 600.0f) Cands["seacliff"].push_back(c);
                else if (Relief < 25.0f) Cands["seaflat"].push_back(c);
                else if (Relief < 120.0f) Cands["sealow"].push_back(c);
            }
    std::vector<FSite> Out;
    const char* Order[] = { "sealow", "seacliff", "seaflat", "lakeshallow", "lakedeep", "lakeoutlet" };
    for (const char* Cl : Order)
    {
        const auto& V = Cands[Cl];
        printf("%-12s %zu candidate cells\n", Cl, V.size());
        int Got = 0;
        for (int t = 0; t < 40 && Got < PerClass && !V.empty(); t++)
        {
            const int c = V[(size_t)(t * 7919 + 13) % V.size()];
            double D[3]; DirOfCell(P, c, D);
            FSite S; S.Class = Cl;
            const bool bLake = std::string(Cl).rfind("lake", 0) == 0;
            if (!CentreOnCoast(P, SNB, D, 3.0 * P.Cell * 0.01, 100.0, bLake, S)) continue;
            Out.push_back(S);
            Got++;
        }
    }
    return Out;
}

// ---------------------------------------------------------------------------------------------
// Views
// ---------------------------------------------------------------------------------------------

/** A mesh of cell CellM over a window WidthM around C (Px px): its heights at the grid's points
 *  (the samples at the cell's footprint), bilinear to the pixels. Shaped or today's. */
static std::vector<double> MeshHeights(const FPlanet& P, const FSampler& SNB, const double C[3], double WidthM, int Px, double CellM, bool bShaped,
    const std::vector<FCoast>* PixelCoast)
{
    double E1[3], E2[3]; Frame(C, E1, E2);
    const int G = (int)std::ceil(WidthM / CellM) + 2;
    // The grid anchored to a fixed lattice (multiples of CellM from the window's centre).
    std::vector<double> Grid(G * G);
    ParallelFor(G * G, [&](int k) {
        const int x = k % G, y = k / G;
        const double U = (x - G / 2) * CellM, V = (y - G / 2) * CellM;
        double D[3]; Offset(P, C, E1, E2, U, V, D);
        const FWarpPoint W = WarpOf(P, D);
        if (bShaped)
        {
            const FCoast Co = CoastOf(P, SNB, W);
            Grid[k] = HeightShaped(P, SNB, W, CellM * 100.0, Co);
        }
        else
            Grid[k] = HeightToday(P, W, CellM * 100.0);
    });
    (void)PixelCoast;
    std::vector<double> H(Px * Px);
    const double Pix = WidthM / Px;
    for (int y = 0; y < Px; y++)
        for (int x = 0; x < Px; x++)
        {
            const double U = ((x + 0.5) - Px * 0.5) * Pix, V = (Px * 0.5 - (y + 0.5)) * Pix;
            const double Gx = U / CellM + G / 2, Gy = V / CellM + G / 2;
            const int X0 = std::clamp((int)std::floor(Gx), 0, G - 2), Y0 = std::clamp((int)std::floor(Gy), 0, G - 2);
            const double Fx = Gx - X0, Fy = Gy - Y0;
            const double A = Grid[Y0 * G + X0], B = Grid[Y0 * G + X0 + 1], Cc = Grid[(Y0 + 1) * G + X0], D = Grid[(Y0 + 1) * G + X0 + 1];
            H[y * Px + x] = (A * (1 - Fx) + B * Fx) * (1 - Fy) + (Cc * (1 - Fx) + D * Fx) * Fy;
        }
    return H;
}

static float3 Hillshade(const std::vector<double>& H, int Px, double Pix, int x, int y)
{
    const int x0 = std::max(x - 1, 0), x1 = std::min(x + 1, Px - 1), y0 = std::max(y - 1, 0), y1 = std::min(y + 1, Px - 1);
    const double dx = (H[y * Px + x1] - H[y * Px + x0]) / ((x1 - x0) * Pix), dy = (H[y0 * Px + x] - H[y1 * Px + x]) / ((y1 - y0) * Pix);
    const double Nx = -dx, Ny = -dy, Nz = 1, L = std::sqrt(Nx * Nx + Ny * Ny + Nz * Nz);
    const double Shade = std::clamp((Nx * -0.5 + Ny * 0.5 + Nz * 0.7071) / L, 0.0, 1.0);
    const double h = H[y * Px + x];
    const double t = std::clamp((h + 50.0) / 600.0, 0.0, 1.0);
    const float3 Base((float)(0.55 + 0.3 * t), (float)(0.6 + 0.2 * t), (float)(0.42 + 0.35 * t));
    return Base * (float)(0.3 + 0.8 * Shade);
}

static std::vector<float3> Panel(const std::vector<double>& H, const std::vector<char>& Water, const std::vector<double>& Level, const std::vector<char>& Line,
    int Px, double Pix)
{
    std::vector<float3> Out(Px * Px);
    for (int y = 0; y < Px; y++)
        for (int x = 0; x < Px; x++)
        {
            const int k = y * Px + x;
            float3 C = Hillshade(H, Px, Pix, x, y);
            if (Water[k])
            {
                const double Depth = Level[k] - H[k];
                // Water over the mesh: by its depth; where the mesh stands over it (shown anyway:
                // the map's water), a lighter tint so it reads as "covered by CoverPS".
                if (Depth >= 0.0)
                {
                    const float t = (float)std::clamp(Depth / 8.0, 0.0, 1.0);
                    C = lerp(float3(0.35f, 0.65f, 0.75f), float3(0.05f, 0.18f, 0.4f), t);
                }
                else C = lerp(C, float3(0.4f, 0.7f, 0.95f), 0.75f);
            }
            if (Line[k]) C = float3(0.95f, 0.1f, 0.1f);
            Out[k] = C;
        }
    return Out;
}

static void Views(const FPlanet& P, const FSampler& SNB, const std::vector<FSite>& Sites, double WidthM, int Px, const std::string& Tag)
{
    const double Cells[4] = { 2.0, 16.0, 64.0, 256.0 };
    std::map<std::string, int> Count;
    for (const FSite& S : Sites)
    {
        const int K = Count[S.Class]++;
        const double Pix = WidthM / Px;
        double E1[3], E2[3]; Frame(S.C, E1, E2);
        // The map at the pixels: its water and coastline.
        std::vector<FCoast> Co(Px * Px);
        ParallelFor(Px * Px, [&](int k) {
            const int x = k % Px, y = k / Px;
            double D[3]; Offset(P, S.C, E1, E2, ((x + 0.5) - Px * 0.5) * Pix, (Px * 0.5 - (y + 0.5)) * Pix, D);
            Co[k] = CoastOf(P, SNB, WarpOf(P, D));
        });
        std::vector<char> Line(Px * Px, 0), MapWater(Px * Px, 0);
        std::vector<double> MapLevel(Px * Px);
        for (int y = 0; y < Px; y++)
            for (int x = 0; x < Px; x++)
            {
                const int k = y * Px + x;
                MapWater[k] = Co[k].bWater();
                MapLevel[k] = Co[k].L;
                if (x + 1 < Px && Co[k].bWater() != Co[k + 1].bWater()) Line[k] = 1;
                if (y + 1 < Px && Co[k].bWater() != Co[k + Px].bWater()) Line[k] = 1;
            }
        std::vector<std::vector<float3>> Top, Bottom;
        for (double Cell : Cells)
        {
            const std::vector<double> Ht = MeshHeights(P, SNB, S.C, WidthM, Px, Cell, false, nullptr);
            std::vector<char> Wt(Px * Px);
            std::vector<double> Lt(Px * Px);
            ParallelFor(Px * Px, [&](int k) {
                const int x = k % Px, y = k / Px;
                double D[3]; Offset(P, S.C, E1, E2, ((x + 0.5) - Px * 0.5) * Pix, (Px * 0.5 - (y + 0.5)) * Pix, D);
                double L; Wt[k] = WaterToday(P, WarpOf(P, D), Ht[k], &L); Lt[k] = L;
            });
            Top.push_back(Panel(Ht, Wt, Lt, Line, Px, Pix));
            const std::vector<double> Hs = MeshHeights(P, SNB, S.C, WidthM, Px, Cell, true, nullptr);
            Bottom.push_back(Panel(Hs, MapWater, MapLevel, Line, Px, Pix));
        }
        const std::string Name = Tag + "_water_" + S.Class + std::to_string(K);
        // Two rows: today, shaped.
        const int Gap = 8, W = 4 * Px + 3 * Gap, Hh = 2 * Px + Gap;
        std::vector<float3> Out(W * Hh, float3(1.0f));
        for (int r = 0; r < 2; r++)
            for (int n = 0; n < 4; n++)
                for (int y = 0; y < Px; y++)
                    for (int x = 0; x < Px; x++)
                        Out[(r * (Px + Gap) + y) * W + n * (Px + Gap) + x] = (r == 0 ? Top : Bottom)[n][y * Px + x];
        WritePPM(Name + ".ppm", W, Hh, Out);
        // The section: along the landward direction through the centre, 1 m samples over WidthM,
        // today's (grey) and shaped (black) at 2 m and 64 m cells, the level (blue), the map's coast (red).
        {
            const int Ns = (int)WidthM;
            std::vector<double> T2(Ns), T64(Ns), S2(Ns), S64(Ns), Lv(Ns);
            std::vector<char> Wm(Ns);
            double F1[3], F2[3]; Frame(S.C, F1, F2);
            const double Au = F1[0] * S.Along[0] + F1[1] * S.Along[1] + F1[2] * S.Along[2];
            const double Av = F2[0] * S.Along[0] + F2[1] * S.Along[1] + F2[2] * S.Along[2];
            auto At = [&](double T, double Out[3]) { Offset(P, S.C, F1, F2, Au * T, Av * T, Out); };
            auto MeshAt = [&](double T, double Cell, bool bShaped) {
                // Linear between the cell's lattice points along the line.
                const double G = T / Cell, G0 = std::floor(G), F = G - G0;
                double V[2];
                for (int t = 0; t < 2; t++)
                {
                    double D[3]; At((G0 + t) * Cell, D);
                    const FWarpPoint Wp = WarpOf(P, D);
                    if (bShaped) { const FCoast C2 = CoastOf(P, SNB, Wp); V[t] = HeightShaped(P, SNB, Wp, Cell * 100.0, C2); }
                    else V[t] = HeightToday(P, Wp, Cell * 100.0);
                }
                return V[0] * (1 - F) + V[1] * F;
            };
            ParallelFor(Ns, [&](int i) {
                const double T = i - Ns / 2;
                T2[i] = MeshAt(T, 2.0, false); T64[i] = MeshAt(T, 64.0, false);
                S2[i] = MeshAt(T, 2.0, true); S64[i] = MeshAt(T, 64.0, true);
                double D[3]; At(T, D);
                const FCoast C2 = CoastOf(P, SNB, WarpOf(P, D));
                Lv[i] = C2.L; Wm[i] = C2.bWater();
            });
            // Plot: 1200 x 400, the vertical range round the level.
            const int Wd = 1200, Hd = 400;
            double Lo = 1e30, Hi = -1e30;
            for (int i = 0; i < Ns; i++) { for (double v : { T2[i], S2[i], T64[i], S64[i] }) { Lo = std::min(Lo, v); Hi = std::max(Hi, v); } }
            const double Lc = Lv[Ns / 2];
            Lo = std::max(Lo, Lc - 40.0); Hi = std::min(Hi, Lc + 40.0); if (Hi - Lo < 4) { Lo = Lc - 2; Hi = Lc + 2; }
            std::vector<float3> Img(Wd * Hd, float3(1.0f));
            auto Plot = [&](const std::vector<double>& Y, float3 Col) {
                for (int x = 0; x < Wd; x++)
                {
                    const int i = std::min((int)((double)x / Wd * Ns), Ns - 1);
                    const int y = (int)std::lround((Hi - Y[i]) / (Hi - Lo) * (Hd - 1));
                    for (int dy = -1; dy <= 1; dy++) if (y + dy >= 0 && y + dy < Hd) Img[(y + dy) * Wd + x] = Col;
                }
            };
            for (int x = 0; x < Wd; x++)
            {
                const int i = std::min((int)((double)x / Wd * Ns), Ns - 1);
                if (Wm[i]) for (int y = (int)std::lround((Hi - Lv[i]) / (Hi - Lo) * (Hd - 1)); y < Hd; y++) if (y >= 0) Img[y * Wd + x] = float3(0.82f, 0.9f, 1.0f);
                if (i > 0 && Wm[i] != Wm[i - 1]) for (int y = 0; y < Hd; y++) Img[y * Wd + x] = float3(1.0f, 0.3f, 0.3f);
            }
            Plot(Lv, float3(0.2f, 0.4f, 1.0f));
            Plot(T64, float3(0.75f, 0.75f, 0.75f));
            Plot(T2, float3(0.55f, 0.55f, 0.55f));
            Plot(S64, float3(0.55f, 0.35f, 0.15f));
            Plot(S2, float3(0.0f, 0.0f, 0.0f));
            WritePPM(Name + "_sec.ppm", Wd, Hd, Img);
            printf("  %s: section %.0f m, heights %.1f..%.1f m, level %.1f m\n", Name.c_str(), WidthM, Lo, Hi, Lc);
        }
        const FCoast C0 = CoastOf(P, SNB, WarpOf(P, S.C));
        printf("%s: %s, level %.1f m, relief %.0f m, slope %.3f, cliff %.2f, band %.0f m\n", Name.c_str(), C0.bLake ? "lake" : "sea", C0.L, C0.Relief, C0.G,
            C0.Style.Cliff, C0.Style.BandM);
        fflush(stdout);
    }
}

// ---------------------------------------------------------------------------------------------
// Measures
// ---------------------------------------------------------------------------------------------

struct FStat
{
    std::vector<double> V;
    void Add(double X) { V.push_back(X); }
    double Q(double q) { if (V.empty()) return 0; std::sort(V.begin(), V.end()); return V[std::min((size_t)(q * V.size()), V.size() - 1)]; }
    double Max() { return V.empty() ? 0 : *std::max_element(V.begin(), V.end()); }
};

static void Lod(const FPlanet& P, const FSampler& SNB, const std::vector<FSite>& Sites)
{
    const double Cells[5] = { 1.0, 4.0, 16.0, 64.0, 256.0 };
    const int Lines = (int)Env("LINES", 24);
    const double HalfLen = 600.0;
    std::map<std::string, std::array<FStat, 10>> Move;      // [cell][today/shaped]
    std::map<std::string, std::array<double, 4>> Films;     // today water, today film, shaped water, shaped film (m of line)
    std::map<std::string, std::array<FStat, 2>> Slope;      // today, shaped (1 m)
    std::map<std::string, std::array<int, 2>> Lost;         // crossings missing at some level
    std::map<std::string, std::array<FStat, 10>> Poke;      // [cell][today/shaped]: the mesh over the level where the finest (today) or the map (shaped) has water
    for (const FSite& S : Sites)
    {
        double F1[3], F2[3]; Frame(S.C, F1, F2);
        const double Au = F1[0] * S.Along[0] + F1[1] * S.Along[1] + F1[2] * S.Along[2];
        const double Av = F2[0] * S.Along[0] + F2[1] * S.Along[1] + F2[2] * S.Along[2];
        // Lines parallel to the landward direction, spaced along the shore.
        for (int l = 0; l < Lines; l++)
        {
            const double Side = (l - Lines / 2) * 40.0;
            const double Cu = -Av * Side, Cv = Au * Side;   // across
            const int Ns = (int)(2 * HalfLen);
            auto PointAt = [&](double T, double Out[3]) { Offset(P, S.C, F1, F2, Cu + Au * T, Cv + Av * T, Out); };
            // 1 m samples: the map, today's and the shaped heights at every cell size (the mesh:
            // linear between the cell's points along the line).
            std::vector<FCoast> Co(Ns + 1);
            std::vector<FWarpPoint> Wp(Ns + 1);
            ParallelFor(Ns + 1, [&](int i) {
                double D[3]; PointAt(i - HalfLen, D);
                Wp[i] = WarpOf(P, D);
                Co[i] = CoastOf(P, SNB, Wp[i]);
            });
            if (Co[0].bLake != Co[Ns].bLake) continue;
            // The map's crossings.
            std::vector<double> MapX;
            for (int i = 0; i < Ns; i++) if (Co[i].bWater() != Co[i + 1].bWater()) MapX.push_back(i - HalfLen + 0.5);
            if (MapX.empty()) continue;
            const double L = Co[Ns / 2].L;
            std::array<std::vector<double>, 5> Today, Shaped;
            for (int c = 0; c < 5; c++)
            {
                const double Cell = Cells[c];
                const int G0 = (int)std::floor(-HalfLen / Cell) - 1, G1 = (int)std::ceil(HalfLen / Cell) + 1;
                std::vector<double> Gt(G1 - G0 + 1), Gs(G1 - G0 + 1);
                ParallelFor(G1 - G0 + 1, [&](int k) {
                    double D[3]; PointAt((G0 + k) * Cell, D);
                    const FWarpPoint W = WarpOf(P, D);
                    Gt[k] = HeightToday(P, W, Cell * 100.0);
                    Gs[k] = HeightShaped(P, SNB, W, Cell * 100.0, CoastOf(P, SNB, W));
                });
                auto At = [&](const std::vector<double>& G, double T) {
                    const double X = T / Cell - G0; const int K = std::clamp((int)std::floor(X), 0, (int)G.size() - 2); const double F = X - K;
                    return G[K] * (1 - F) + G[K + 1] * F;
                };
                Today[c].resize(Ns + 1); Shaped[c].resize(Ns + 1);
                for (int i = 0; i <= Ns; i++) { Today[c][i] = At(Gt, i - HalfLen); Shaped[c][i] = At(Gs, i - HalfLen); }
            }
            auto Crossings = [&](const std::vector<double>& H, double Lv) {
                std::vector<double> X;
                for (int i = 0; i < Ns; i++) if ((H[i] < Lv) != (H[i + 1] < Lv)) X.push_back(i - HalfLen + (Lv - H[i]) / (H[i + 1] - H[i]));
                return X;
            };
            auto Nearest = [](const std::vector<double>& X, double T) { double B = 1e30; for (double x : X) B = std::min(B, std::fabs(x - T)); return B; };
            // Today: each level against its own finest's crossings; shaped: against the map's.
            const std::vector<double> Ref = Crossings(Today[0], L);
            for (int c = 0; c < 5; c++)
            {
                const std::vector<double> Xt = Crossings(Today[c], L), Xs = Crossings(Shaped[c], L);
                for (double x : Ref) { const double m = Nearest(Xt, x); if (m < 1e29) Move[S.Class][c * 2].Add(m); else Lost[S.Class][0]++; }
                for (double x : MapX) { const double m = Nearest(Xs, x); if (m < 1e29) Move[S.Class][c * 2 + 1].Add(m); else Lost[S.Class][1]++; }
            }
            // The pokes: each level's mesh over the level where the water is (today: its finest's).
            for (int i = 0; i <= Ns; i++)
            {
                double Lv;
                const bool Wt = WaterToday(P, Wp[i], Today[0][i], &Lv);
                for (int c = 0; c < 5; c++)
                {
                    if (Wt) Poke[S.Class][c * 2].Add(std::max(Today[c][i] - Lv, 0.0));
                    if (Co[i].bWater()) Poke[S.Class][c * 2 + 1].Add(std::max(Shaped[c][i] - Co[i].L, 0.0));
                }
            }
            // Films at the finest: water under 10 cm within 300 m of the shore.
            for (int i = 0; i <= Ns; i++)
            {
                const double T = i - HalfLen;
                double Lv;
                const bool Wt = WaterToday(P, Wp[i], Today[0][i], &Lv);
                if (Wt && Nearest(Ref, T) < 300.0) { Films[S.Class][0] += 1; if (Lv - Today[0][i] < 0.1) Films[S.Class][1] += 1; }
                if (Co[i].bWater() && Nearest(MapX, T) < 300.0) { Films[S.Class][2] += 1; if (Co[i].L - Shaped[0][i] < 0.1) Films[S.Class][3] += 1; }
                if (i > 0) { Slope[S.Class][0].Add(std::fabs(Today[0][i] - Today[0][i - 1])); Slope[S.Class][1].Add(std::fabs(Shaped[0][i] - Shaped[0][i - 1])); }
            }
        }
        printf("."); fflush(stdout);
    }
    printf("\n");
    printf("The shoreline's movement with the detail level (m: median / p95 / max; today: each level's mesh against today's finest; shaped: against the map's coastline)\n");
    for (auto& [Cl, M] : Move)
    {
        printf("%-12s", Cl.c_str());
        for (int c = 0; c < 5; c++) printf("  %4.0fm %5.1f/%6.1f/%7.1f | %4.1f/%5.1f/%6.1f", Cells[c], M[c * 2].Q(0.5), M[c * 2].Q(0.95), M[c * 2].Max(), M[c * 2 + 1].Q(0.5), M[c * 2 + 1].Q(0.95), M[c * 2 + 1].Max());
        printf("   lost %d | %d\n", Lost[Cl][0], Lost[Cl][1]);
    }
    printf("The mesh over the water where the water is (m: p95 / p99 / max; today's mesh where today's finest has water | the shaped mesh where the map has it)\n");
    for (auto& [Cl, M] : Poke)
    {
        printf("%-12s", Cl.c_str());
        for (int c = 0; c < 5; c++) printf("  %4.0fm %5.2f/%5.2f/%6.2f | %5.2f/%5.2f/%6.2f", Cells[c], M[c * 2].Q(0.95), M[c * 2].Q(0.99), M[c * 2].Max(), M[c * 2 + 1].Q(0.95), M[c * 2 + 1].Q(0.99), M[c * 2 + 1].Max());
        printf("\n");
    }
    printf("Films (water under 10 cm within 300 m of the shore, of the water there): today | shaped\n");
    for (auto& [Cl, F] : Films) printf("%-12s %5.1f%% of %6.0f m | %5.1f%% of %6.0f m\n", Cl.c_str(), 100.0 * F[1] / std::max(F[0], 1.0), F[0], 100.0 * F[3] / std::max(F[2], 1.0), F[2]);
    printf("Slope at 1 m (p99 / max): today | shaped\n");
    for (auto& [Cl, Sl] : Slope) printf("%-12s %.3f / %.3f | %.3f / %.3f\n", Cl.c_str(), Sl[0].Q(0.99), Sl[0].Max(), Sl[1].Q(0.99), Sl[1].Max());
}

static void Cost(const FPlanet& P, const FSampler& SNB, const std::vector<FSite>& Sites)
{
    // Points near the shore (within 300 m) and inland (2 km in), one thread.
    std::vector<FWarpPoint> Near, Far;
    for (const FSite& S : Sites)
    {
        double F1[3], F2[3]; Frame(S.C, F1, F2);
        for (int i = 0; i < 200; i++)
        {
            const double T = (i % 20 - 10) * 30.0, A = (i / 20 - 5) * 50.0;
            double D[3]; Offset(P, S.C, F1, F2, T + A * 0.3, A, D); Near.push_back(WarpOf(P, D));
            double Dl[3]; Offset(P, S.C, F1, F2, 2000.0 + T, A, Dl); Far.push_back(WarpOf(P, Dl));
        }
    }
    for (int Which = 0; Which < 2; Which++)
    {
        const std::vector<FWarpPoint>& V = Which == 0 ? Near : Far;
        for (double Fp : { 100.0, 1600.0 })
        {
            double Sum = 0; int Coast = 0;
            auto T0 = Now();
            for (const FWarpPoint& W : V) Sum += HeightToday(P, W, Fp);
            const double Today = (Now() - T0) / V.size() * 1e6;
            T0 = Now();
            for (const FWarpPoint& W : V)
            {
                // The gate: the sample's own surface far from any level skips the coast surface.
                const FSurfaceAt S = SurfaceOf(P, SNB, W, Fp, false);
                const double H = S.Surface + DetailOf(P, SNB, W, Fp, S.Bake, S.DetailScale);
                const auto Lake = const_cast<FSampler&>(SNB).VoxelLandLakeAt(DF(W.Q[0]), DF(W.Q[1]), DF(W.Q[2]), false);
                const double L = Lake.Weight > 0.0f ? Lake.Level : 0.0;
                if (std::fabs(H - L) > GGateM) { Sum += H; continue; }
                Coast++;
                const FCoast C = CoastOf(P, SNB, W);
                Sum += C.bRiver ? H : VoxelLandWaterShape(GKnobs, C.Style, (float)H, (float)C.L, C.E, C.D);
            }
            const double Shaped = (Now() - T0) / V.size() * 1e6;
            printf("cost %s, footprint %4.0f cm: today %.2f us, shaped %.2f us (x%.2f; %d%% within the gate)  [%g]\n", Which == 0 ? "near the shore" : "2 km inland  ",
                Fp, Today, Shaped, Shaped / Today, (int)(100.0 * Coast / V.size()), Sum * 1e-30);
        }
    }
}

int main(int argc, char** argv)
{
    if (argc < 5) { printf("water_harness Tag N RadiusM sites|views|lod|cost\n"); return 1; }
    const std::string Tag = argv[1];
    const int N = atoi(argv[2]);
    const double RadiusM = atof(argv[3]);
    const std::string Mode = argv[4];
    FPlanet P;
    Load(P, Tag, N, RadiusM, 1.0, HarnessGullyStrength());
    GFcM = Env("FC", 20.0);
    GGateM = Env("GATE", 60.0);
    GShelfLake = Env("SHELF_LAKE", 0.03); GShelfLakeCap = Env("SHELF_LAKE_CAP", 8.0);
    GShelfSea = Env("SHELF_SEA", 0.005); GShelfSeaCap = Env("SHELF_SEA_CAP", 8.0);
    GEngineMap = Env("MAP", 0.0) > 0.0;
    BuildCoarseMap(P);
    GKnobs.BeachK = (float)Env("BEACH_K", 0.3);
    GKnobs.CliffReliefM = (float)Env("CLIFF_RELIEF", 150.0);
    GKnobs.CliffSlope = (float)Env("CLIFF_SLOPE", 0.15);
    GKnobs.MinSlope = (float)Env("MIN_SLOPE", 0.01);
    GKnobs.BandM = (float)Env("BAND", 250.0);
    GKnobs.CliffBandM = (float)Env("CLIFF_BAND", 40.0);
    GKnobs.WaterK = (float)Env("WATER_K", 1.0);
    GKnobs.ClampM = (float)Env("CLAMP", 60.0);
    GKnobs.GMin = (float)Env("GMIN", 0.004);
    printf("water map: F_c %.0f m; beach k %.2f, cliff from relief %.0f m or slope %.2f, least slope %.3f, band %.0f m (cliff %.0f m), water k %.2f, clamp %.0f m, g_min %.4f\n",
        GFcM, GKnobs.BeachK, GKnobs.CliffReliefM, GKnobs.CliffSlope, GKnobs.MinSlope, GKnobs.BandM, GKnobs.CliffBandM, GKnobs.WaterK, GKnobs.ClampM, GKnobs.GMin);
    // The shaped chain: the lakes' bench off (the shaping replaces it).
    FSampler SNB = P.S;
    SNB.LandLakeShoreBand = 0.0f;
    const int PerClass = (int)Env("SITES", 2);
    const std::vector<FSite> Sites = FindSites(P, SNB, PerClass);
    for (const FSite& S : Sites)
        printf("site %-12s at (%.5f, %.5f, %.5f)\n", S.Class.c_str(), S.C[0], S.C[1], S.C[2]);
    if (Mode == "sites") return 0;
    if (Mode == "probe")
    {
        // PROBE_SITE (index), along the site's frame's E1 from -W/2 to W/2 (PROBE_V: m along E2), every PROBE_STEP m.
        const FSite& S = Sites[(size_t)Env("PROBE_SITE", 0)];
        double E1[3], E2[3]; Frame(S.C, E1, E2);
        const double W = Env("WIDTH", 1600.0), V = Env("PROBE_V", 0.0), St = Env("PROBE_STEP", 20.0);
        for (double U = -W / 2; U <= W / 2; U += St)
        {
            double D[3]; Offset(P, S.C, E1, E2, U, V, D);
            const FWarpPoint Wp = WarpOf(P, D);
            const FCoast C = CoastOf(P, SNB, Wp);
            const auto Lk = const_cast<FSampler&>(SNB).VoxelLandLakeAt(DF(Wp.Q[0]), DF(Wp.Q[1]), DF(Wp.Q[2]), false);
            printf("u %7.0f  weight %.3f level %8.2f  sc %9.2f e %8.2f g %.4f d %8.1f river %d  today %9.2f shaped %9.2f\n", U, Lk.Weight, C.L, C.Sc, C.E, C.G, C.D, (int)C.bRiver,
                HeightToday(P, Wp, 200.0), HeightShaped(P, SNB, Wp, 200.0, C));
        }
        return 0;
    }
    if (Mode == "parity")
    {
        // WM2: the plugin's shaping (VoxelLandCoastShape.ush in the CPU sampler, the density's way)
        // against this harness's (MAP=1: WM1's map, WM0's shaping) on the same points: a grid over
        // each site at several footprints. Needs MAP=1.
        if (!GEngineMap) { printf("parity needs MAP=1\n"); return 1; }
        FSampler SE = SNB;
        SE.LandWaterMap = GWaterMap.data();
        SE.LandWaterLevel = GWaterLevels.data();
        SE.LandHasWaterMap = 1;
        SE.LandDetailAmplitude = (float)P.DetailAmp;
        SE.LandWaterShapeA = float4(GKnobs.BeachK, GKnobs.MinSlope, GKnobs.BandM, GKnobs.CliffBandM);
        SE.LandWaterShapeB = float4(GKnobs.CliffSlope, GKnobs.CliffReliefM, (float)(GFcM * 100.0), (float)GGateM);
        SE.LandWaterShelf = float4((float)GShelfLake, (float)GShelfLakeCap, (float)GShelfSea, (float)GShelfSeaCap);
        const double W = Env("WIDTH", 1600.0);
        const int Nn = (int)Env("PARITY_N", 41);
        double MaxDiff = 0, SumDiff = 0; long Count = 0, WaterDiffer = 0, Shaped = 0;
        double MaxGradErr = 0; long GradCount = 0;
        std::vector<double> GradErrs;
        for (const FSite& S : Sites)
        {
            double E1[3], E2[3]; Frame(S.C, E1, E2);
            double SiteMax = 0;
            for (int j = 0; j < Nn; j++) for (int i = 0; i < Nn; i++)
            {
                double D[3]; Offset(P, S.C, E1, E2, (i / double(Nn - 1) - 0.5) * W, (j / double(Nn - 1) - 0.5) * W, D);
                const FWarpPoint Wp = WarpOf(P, D);
                const FCoast C = CoastOf(P, SNB, Wp);
                for (const double Fp : { 200.0, 1600.0, 6400.0 })
                {
                    const double Ref = HeightShaped(P, SNB, Wp, Fp, C);
                    const FSurfaceAt Su = SurfaceOf(P, SE, Wp, Fp, false);
                    const double Sm = Su.Surface + DetailOf(P, SE, Wp, Fp, Su.Bake, Su.DetailScale);
                    const auto Cs = SE.VoxelLandCoastShapeAt(DF(Wp.SP[0]), DF(Wp.SP[1]), DF(Wp.SP[2]), DF(Wp.Q[0]), DF(Wp.Q[1]), DF(Wp.Q[2]),
                        Wp.DW[0], Wp.DW[1], Wp.DW[2], (float)Sm, Fp == 200.0);
                    const double Got = Sm + Cs.Delta;
                    const double Diff = std::fabs(Got - Ref);
                    MaxDiff = std::max(MaxDiff, Diff); SiteMax = std::max(SiteMax, Diff); SumDiff += Diff; Count++;
                    Shaped += Cs.bShaped ? 1 : 0;
                    // The coastline's guarantee: near the coastline (|d| under the clamp's reach) the
                    // shaped height is on e's side of the level, at every footprint.
                    if (Cs.bShaped && !Cs.bRiver && std::fabs(Cs.D) < 60.0f && std::fabs(Cs.E) > 0.05f && ((Got < Cs.Level) != (Cs.E < 0.0f))) WaterDiffer++;
                    // The gradient against central differences 2 m apart (the shaped height, at 2 m footprint).
                    if (Fp == 200.0 && Cs.bShaped)
                    {
                        double Num[2], NumS[2]; bool bOk = true;
                        for (int a = 0; a < 2; a++)
                        {
                            const double* Ax = a == 0 ? E1 : E2;
                            double Hs[2], Ss[2];
                            for (int sgn = 0; sgn < 2; sgn++)
                            {
                                double D2[3]; for (int c = 0; c < 3; c++) D2[c] = D[c] + Ax[c] * (sgn ? 1.0 : -1.0) * 100.0 / P.SeaRadius;
                                Normalize(D2);
                                const FWarpPoint W2 = WarpOf(P, D2);
                                const FSurfaceAt S2 = SurfaceOf(P, SE, W2, Fp, false);
                                const double Sm2 = S2.Surface + DetailOf(P, SE, W2, Fp, S2.Bake, S2.DetailScale);
                                const auto C2 = SE.VoxelLandCoastShapeAt(DF(W2.SP[0]), DF(W2.SP[1]), DF(W2.SP[2]), DF(W2.Q[0]), DF(W2.Q[1]), DF(W2.Q[2]),
                                    W2.DW[0], W2.DW[1], W2.DW[2], (float)Sm2, false);
                                if (!C2.bShaped) bOk = false;
                                Hs[sgn] = Sm2 + C2.Delta;
                                Ss[sgn] = Sm2;
                            }
                            Num[a] = (Hs[1] - Hs[0]) / 2.0;
                            NumS[a] = (Ss[1] - Ss[0]) / 2.0;
                        }
                        if (bOk)
                        {
                            const double A0 = Cs.Gradient.x * E1[0] + Cs.Gradient.y * E1[1] + Cs.Gradient.z * E1[2];
                            const double A1 = Cs.Gradient.x * E2[0] + Cs.Gradient.y * E2[1] + Cs.Gradient.z * E2[2];
                            // The shaped height's slope against the surface's scaled plus the shaping's own.
                            MaxGradErr = std::max(MaxGradErr, std::hypot(Cs.Scale * NumS[0] + A0 - Num[0], Cs.Scale * NumS[1] + A1 - Num[1]));
                            GradErrs.push_back(std::hypot(Cs.Scale * NumS[0] + A0 - Num[0], Cs.Scale * NumS[1] + A1 - Num[1]));
                            GradCount++;
                        }
                    }
                }
            }
            printf("parity %-12s max |plugin - harness| %.4f m\n", S.Class.c_str(), SiteMax);
        }
        std::sort(GradErrs.begin(), GradErrs.end());
        const double GradP99 = GradErrs.empty() ? 0.0 : GradErrs[size_t(0.99 * (GradErrs.size() - 1))];
        const double GradP50 = GradErrs.empty() ? 0.0 : GradErrs[GradErrs.size() / 2];
        printf("parity: %ld samples (%ld shaped), |plugin - harness| mean %.5f max %.4f m; shaped heights on the wrong side of the level within 60 m of the coastline (|e| > 5 cm) %ld\n",
            Count, Shaped, SumDiff / std::max(Count, 1L), MaxDiff, WaterDiffer);
        printf("gradient: the shaped height's slope against Scale x the surface's + the shaping's own, 2 m differences: %ld points, error median %.4f p99 %.4f max %.4f m/m\n",
            GradCount, GradP50, GradP99, MaxGradErr);
        return 0;
    }
    if (Mode == "rings")
    {
        // WM3: the ocean's rings over the shaped terrain at several cell sizes, by W9b's rules (each
        // vertex at its own texel's level; the level-jump cull) and by WM3's (the dilated level, no
        // level cull, the pixel's level discard), against the water a perfect surface would show
        // over that cell size's terrain mesh (the map's body where the mesh lies under its level).
        // The land cull is the plugin's (500 cm + 3.5 x (2.83 cell), as RingCull). Needs MAP=1.
        if (!GEngineMap) { printf("rings needs MAP=1\n"); return 1; }
        FSampler SE = SNB;
        SE.LandWaterMap = GWaterMap.data(); SE.LandWaterLevel = GWaterLevels.data(); SE.LandHasWaterMap = 1;
        SE.LandDetailAmplitude = (float)P.DetailAmp;
        SE.LandWaterShapeA = float4(GKnobs.BeachK, GKnobs.MinSlope, GKnobs.BandM, GKnobs.CliffBandM);
        SE.LandWaterShapeB = float4(GKnobs.CliffSlope, GKnobs.CliffReliefM, (float)(GFcM * 100.0), (float)GGateM);
        SE.LandWaterShelf = float4((float)GShelfLake, (float)GShelfLakeCap, (float)GShelfSea, (float)GShelfSeaCap);
        const double W = Env("WIDTH", 1600.0);
        const double Px = Env("RING_PX", 8.0);
        const int Np = (int)(W / Px);
        const float CellM = (float)(P.Cell * 0.01);
        const double RadiusM = P.SeaRadius * 0.01;
        // The plugin's shaped height and the map's water at a point (Fp: footprint, cm).
        auto Shaped = [&](const double D[3], double Fp) {
            const FWarpPoint Wp = WarpOf(P, D);
            const FSurfaceAt Su = SurfaceOf(P, SE, Wp, Fp, false);
            const double Sm = Su.Surface + DetailOf(P, SE, Wp, Fp, Su.Bake, Su.DetailScale);
            const auto Cs = SE.VoxelLandCoastShapeAt(DF(Wp.SP[0]), DF(Wp.SP[1]), DF(Wp.SP[2]), DF(Wp.Q[0]), DF(Wp.Q[1]), DF(Wp.Q[2]),
                Wp.DW[0], Wp.DW[1], Wp.DW[2], (float)Sm, false);
            return Sm + Cs.Delta; };
        struct FWater { bool bLake; bool bBody; float Level; };
        auto WaterOf = [&](const double D[3]) {
            const FWarpPoint Wp = WarpOf(P, D);
            const auto M = GWaterHost.VoxelLandWaterMapAt(float3((float)Wp.Q[0], (float)Wp.Q[1], (float)Wp.Q[2]), (uint)P.N, (uint)P.Pad, (float)RadiusM);
            FWater O; O.bLake = M.Body >= 2u && M.Inside > 0.0f; O.bBody = O.bLake || (M.Body == 1u && M.Distance > -2.0f * CellM);
            O.Level = O.bLake ? M.Level : 0.0f; return O; };
        printf("rings: %.0f m windows, pixels %.0f m; missing / extra water against a perfect surface over each cell size's terrain (%% of that water)\n", W, Px);
        printf("%-12s %6s | %-24s | %-24s\n", "site", "cell", "W9b missing / extra", "WM3 missing / extra");
        for (const FSite& S : Sites)
        {
            double E1[3], E2[3]; Frame(S.C, E1, E2);
            auto At = [&](double U, double V, double D[3]) { Offset(P, S.C, E1, E2, U, V, D); };
            for (const double Cell : { 16.0, 64.0, 256.0 })
            {
                // The texels (centres at (i + 0.5) Cell from the window's corner, a margin of 2 round it).
                const int Nt = (int)std::ceil(W / Cell) + 4;
                const double O0 = -W / 2 - 2 * Cell;
                std::vector<float> TexLevel(Nt * Nt), TexLand(Nt * Nt); std::vector<char> TexLake(Nt * Nt);
                for (int j = 0; j < Nt; j++) for (int i = 0; i < Nt; i++)
                {
                    double D[3]; At(O0 + (i + 0.5) * Cell, O0 + (j + 0.5) * Cell, D);
                    const FWater Wt = WaterOf(D);
                    TexLevel[j * Nt + i] = Wt.Level; TexLake[j * Nt + i] = Wt.bLake;
                    TexLand[j * Nt + i] = (float)Shaped(D, Cell * 100.0);   // the ground's height (m)
                }
                // The vertices at the texels' corners (i, j from 1 to Nt - 1): each reads the texel up
                // and right of it (floor), the land bilinear of the four round it.
                const int Nv = Nt - 1;
                std::vector<float> LevelW9b(Nv * Nv), LevelWM3(Nv * Nv), Mesh(Nv * Nv);
                std::vector<char> CullW9b(Nv * Nv), CullWM3(Nv * Nv);
                auto Tex = [&](int i, int j) { i = std::clamp(i, 0, Nt - 1); j = std::clamp(j, 0, Nt - 1); return j * Nt + i; };
                const float CullM = 5.0f + 3.5f * (2.83f * (float)Cell);
                for (int j = 0; j < Nv; j++) for (int i = 0; i < Nv; i++)
                {
                    const int T = Tex(i + 1, j + 1);
                    const float Land = 0.25f * (TexLand[Tex(i, j)] + TexLand[Tex(i + 1, j)] + TexLand[Tex(i, j + 1)] + TexLand[Tex(i + 1, j + 1)]);
                    double D[3]; At(O0 + (i + 1) * Cell, O0 + (j + 1) * Cell, D);
                    Mesh[j * Nv + i] = (float)Shaped(D, Cell * 100.0);
                    // W9b: its texel's level; culled under land from it, or beside another level.
                    const float L0 = TexLevel[T];
                    bool bJump = false;
                    for (int dj = -1; dj <= 1; dj++) for (int di = -1; di <= 1; di++)
                        bJump = bJump || std::fabs(TexLevel[Tex(i + 1 + di, j + 1 + dj)] - L0) > 1.0f;
                    LevelW9b[j * Nv + i] = L0;
                    CullW9b[j * Nv + i] = bJump || (Land - L0 > CullM);
                    // WM3: the dilated level; the land cull from it.
                    float L1 = L0; bool bDil = false;
                    if (!TexLake[T])
                        for (int dj = -1; dj <= 1; dj++) for (int di = -1; di <= 1; di++)
                        {
                            const int Tn = Tex(i + 1 + di, j + 1 + dj);
                            if (TexLake[Tn] && (!bDil || TexLevel[Tn] > L1)) { L1 = TexLevel[Tn]; bDil = true; }
                        }
                    LevelWM3[j * Nv + i] = L1;
                    CullWM3[j * Nv + i] = Land - L1 > CullM;
                }
                long Ref = 0, MissA = 0, ExtraA = 0, MissB = 0, ExtraB = 0;
                for (int pj = 0; pj < Np; pj++) for (int pi = 0; pi < Np; pi++)
                {
                    const double U = -W / 2 + (pi + 0.5) * Px, V = -W / 2 + (pj + 0.5) * Px;
                    // The cell and the triangle (split along the diagonal from its lower left).
                    const double X = (U - O0) / Cell - 1.0, Y = (V - O0) / Cell - 1.0;
                    const int ci = std::clamp((int)std::floor(X), 0, Nv - 2), cj = std::clamp((int)std::floor(Y), 0, Nv - 2);
                    const double fx = X - ci, fy = Y - cj;
                    const int V00 = cj * Nv + ci, V10 = V00 + 1, V01 = V00 + Nv, V11 = V01 + 1;
                    int A, B, C; double wa, wb, wc;
                    if (fx >= fy) { A = V00; B = V10; C = V11; wa = 1 - fx; wb = fx - fy; wc = fy; }
                    else { A = V00; B = V11; C = V01; wa = 1 - fy; wb = fx; wc = fy - fx; }
                    const double MeshH = Mesh[A] * wa + Mesh[B] * wb + Mesh[C] * wc;
                    double D[3]; At(U, V, D);
                    const FWater Wt = WaterOf(D);
                    // The perfect surface over this terrain mesh.
                    const bool bRef = Wt.bBody && MeshH < Wt.Level;
                    // The pixel's texel's level (the truth's, at this cell size).
                    const int Tp = Tex((int)std::floor((U - O0) / Cell), (int)std::floor((V - O0) / Cell));
                    const float Truth = TexLevel[Tp];
                    const double HA = LevelW9b[A] * wa + LevelW9b[B] * wb + LevelW9b[C] * wc;
                    const bool bA = !CullW9b[A] && !CullW9b[B] && !CullW9b[C] && HA > MeshH && Wt.bBody;
                    const double HB = LevelWM3[A] * wa + LevelWM3[B] * wb + LevelWM3[C] * wc;
                    const bool bB = !CullWM3[A] && !CullWM3[B] && !CullWM3[C] && std::fabs(HB - Truth) <= 1.0 && HB > MeshH && Wt.bBody;
                    Ref += bRef; MissA += bRef && !bA; ExtraA += bA && !bRef; MissB += bRef && !bB; ExtraB += bB && !bRef;
                }
                const double R = std::max(Ref, 1L) * 0.01;
                printf("%-12s %5.0fm | %9.2f%% / %9.2f%% | %9.2f%% / %9.2f%%  (water %ld px)\n", S.Class.c_str(), Cell, MissA / R, ExtraA / R, MissB / R, ExtraB / R, Ref);
            }
        }
        return 0;
    }
    if (Mode == "views") Views(P, SNB, Sites, Env("WIDTH", 1600.0), (int)Env("PX", 400), Tag);
    else if (Mode == "lod") Lod(P, SNB, Sites);
    else if (Mode == "cost") Cost(P, SNB, Sites);
    return 0;
}
