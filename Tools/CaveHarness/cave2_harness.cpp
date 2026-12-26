// The caves' harness (K2a's look test, Design/EditsAndCaves.md, "Caves, second design (K2)"; since
// K2b it reads the engine's field, Shaders/Private/VoxelLandCaves.ush, in the shared HLSL/C++
// subset), carved into the gully harness's planets (its Load: a dumped bake with the full land
// chain).
//
// g++ -O2 -std=c++20 -ffp-contract=off -pthread $(<VoxelPlanets>/Tools/include_flags.sh) -I. cave2_harness.cpp -o cave2_harness
//
// cave2_harness Tag N RadiusM Mode   (Tag_*.f32 from `solve_harness N Tag dump RadiusM`; K0's
// planet: `solve_harness 512 n512 dump 1e6`). Modes:
//   info     the lattice, the parameters, the map's coverage, the sites the other modes use
//   map      the cave map over a region around each valley site: coverage, the style mix, the
//            levels, the sea-cliff measure (Tag_cave2_map_*.ppm)
//   views    sections, plan views per level, the surface with its openings, ray-marched views:
//            passages of each section, each cavern tier, a connector, each entrance kind, a sea
//            cave (Tag_cave2_*.ppm); VIEWS picks from sec, plan, surface, pass, cavern, entrance, sea
//   sites    caverns per tier and entrances per kind per 1,000 km^2 of covered land (the cell sites
//            enumerated), their sizes and depths
//   mouths   openings of the surface per 1,000 km^2 (connected air components 0.7 m into the rock)
//            over 5 km windows on the valley sites' cave systems
//   reach    the share of cave volume reachable from the surface: a lazy 6-neighbour flood at
//            REACH_VOXEL (1 m) through cave air from every place it meets the land, over a
//            REACH_WIDTH (4 km) window on each valley site's cave system; the volume from every
//            cave voxel in REACH_COLUMNS random columns of the inner half
//   slope    |grad| of the cave distance and the carved density near walls (central differences)
//   cost     CPU time per sample: the land chain, the cave term in and out of its band, by part
//   bricks   the brick tree's wanted and surface bricks per level, land alone and with caves,
//            camera above a valley and inside a cavern
//   engine   K2b: the engine's entry points on this planet: the sample from a double-float
//            position (VoxelCaveSampleDF) against the harness's, and the solid-region test
//            (VoxelCaveBoxMayHold) against a grid in each box
// Every Cave* parameter can be set from the environment by its name; the cell counts derive from
// their *M (metres) settings (CavePassageWaveM=400 ...).
#include <map>
#include <unordered_set>
#include <mutex>
#include <cstdlib>
#include <array>
struct FCaveCounters { uint64_t Levels = 0, Near = 0, Detail = 0, Sites = 0; };
static thread_local FCaveCounters GCount;
#define VOXEL_CAVE_COUNT(Name) (GCount.Name++)
#define main gully_main
#include "../LandGullyHarness/gully_harness.cpp"
#undef main

namespace VoxelShader
{
    // The field's inputs (Shaders/Private/VoxelLandCaves.ush; FVoxelCaveConstants in VoxelLandCaves.h holds the engine's defaults, the same as these).
    const uint* CaveBake = nullptr;
    uint CaveOn = 1u, CaveSeed = 0x63617665u, CaveCellsPerBake = 48u, CaveLevelsMax = 3u;
    float CaveCellM = 64.0f;
    // The map's rules.
    float CaveKarstLo = 2.0f, CaveKarstHi = 2.1f;
    float CaveReliefLoM = 40.0f, CaveReliefHiM = 160.0f;
    float CaveTableShare = 0.2f, CaveFloorClearM = 3.0f, CaveBandDepthM = 140.0f;
    float CaveLevelM = 40.0f, CaveLevelReliefM = 350.0f;
    float CaveCanyonShare = 0.55f, CaveCrawlShare = 0.6f, CaveCanyonReliefLoM = 500.0f, CaveCanyonReliefHiM = 1200.0f;
    float CaveTrunkFlowLo = 26.0f, CaveTrunkFlowHi = 32.0f, CaveTrunkGain = 1.0f;
    float CaveEntranceShare = 0.9f;
    // Passages.
    uint CavePassageCells = 5u, CaveWarpCells = 10u, CaveWarpFineCells = 2u, CaveWidthCells = 3u, CaveStyleCells = 6u;
    float CaveWarpAmount = 0.45f, CaveWarpFineAmount = 0.12f, CavePassageOctave = 0.45f;
    float CavePassageWidthM = 4.5f, CaveMinHalfM = 2.5f, CaveWidthSpread = 0.45f, CaveWidthMaxFactor = 2.4f;
    float CaveGradFloor = 0.5f;
    float CaveTubeAspect = 0.8f, CaveFloorFill = 0.55f, CaveCrawlWidth = 2.2f, CaveCrawlAspect = 0.32f;
    float CaveCanyonDepth = 2.5f, CaveCanyonWidth = 0.38f;
    // Levels' altitudes.
    uint CaveTiltCells = 64u, CaveWanderCells = 6u, CaveWanderRegionCells = 40u;
    float CaveTiltM = 18.0f, CaveWanderM = 7.0f, CaveWanderRegionMax = 3.0f, CaveSlopeMax = 1.0f;
    // Connectors and valley mouths.
    uint CaveConnectCells = 12u, CaveMouthCells = 16u, CaveSystemCells = 40u;
    float CaveConnectShare = 0.45f, CaveMouthOpenShare = 0.15f, CaveSystemShare = 0.5f;
    float CaveWallIncisionLoM = 20.0f, CaveWallIncisionHiM = 160.0f, CaveWallOpenShare = 0.5f;
    // Caverns (radius: the horizontal half-size's middle).
    uint CaveCavernCells0 = 8u, CaveCavernCells1 = 32u, CaveCavernCells2 = 128u;
    float CaveCavernRadius0 = 12.0f, CaveCavernRadius1 = 28.0f, CaveCavernRadius2 = 80.0f;
    float CaveCavernShare0 = 0.8f, CaveCavernShare1 = 0.7f, CaveCavernShare2 = 0.5f;
    float CaveCavernSquashMin = 0.35f, CaveCavernSquashMax = 0.6f, CaveCavernWarp = 0.22f, CaveCavernBlendM = 4.0f;
    float CaveCavernReliefShare = 0.15f, CaveCavernReliefMaxM = 40.0f, CaveRubbleM = 1.5f;
    // Entrances.
    uint CaveEntranceCells = 24u;
    float CaveRampDepthM = 70.0f, CaveRampReliefMaxM = 450.0f, CaveRampSlope = 0.6f, CaveRampHillM = 80.0f, CaveSinkholeRadiusM = 22.0f, CaveSinkholeLobes = 0.25f;
    // Cover and gates.
    float CaveCoverM = 15.0f, CaveCoverSlope = 0.4f;
    float CaveDeepCellM = 4.0f, CaveDepthM = 500.0f, CaveShallowDepthM = 150.0f, CaveBandSlackM = 300.0f;
    float CaveMaxRadiusM = 120.0f, CaveEdgeCells = 6.0f;
    // Detail.
    uint CaveRoughOctaves = 6u;
    float CaveRoughRidge = 0.7f, CaveRidgeWaveM = 20.0f;
    float CaveRoughShare = 0.3f, CaveRoughWave = 2.5f, CaveRoughGain = 0.5f, CaveBeddingM = 0.45f, CaveBeddingWaveM = 2.2f, CaveBlendM = 1.5f;
    // Sea caves.
    uint CaveSeaCells = 8u;
    float CaveSeaShare = 0.55f, CaveSeaCoastM = 60.0f, CaveSeaReliefM = 150.0f;
    float CaveSeaRadiusM = 5.0f, CaveSeaTall = 1.6f, CaveSeaZM = 1.5f, CaveSeaFloorM = -2.0f;
    float CaveSeaLengthM = 220.0f, CaveSeaRoofM = 4.0f, CaveSeaCoverM = 70.0f;
#include "../../Shaders/Private/VoxelLandCaves.ush"
}
using VoxelShader::FVoxelCaveSample;
using VoxelShader::FVoxelCaveResult;
using VoxelShader::FVoxelCavePos;
using VoxelShader::FVoxelCaveMap;

// ---------------------------------------------------------------------------------------------
// Set-up
// ---------------------------------------------------------------------------------------------

static void EnvF(const char* Name, float& V) { if (const char* E = getenv(Name)) V = (float)atof(E); }
static void EnvU(const char* Name, uint& V) { if (const char* E = getenv(Name)) V = (uint)atoi(E); }
static double EnvD(const char* Name, double V) { const char* E = getenv(Name); return E ? atof(E) : V; }

static std::vector<float> GBase, GCaveH, GCaveR, GCaveF, GCaveP, GLandC;   // GLandC: the real land at each texel centre (a cell's footprint)
static std::vector<uint32_t> GCaveWords;
static double GKarstThreshold = 0, GKarstCoverage = 0.25;
static int GM = 48;

struct FFaceAt { uint Face; double J, K, A, B; };
static void TexelDir(const FPlanet& P, int Face, int J, int K, double O[3]);
static FFaceAt FaceAt(const FPlanet& P, const double D[3]);
template <typename FGet> static double BakeLerp(const FPlanet& P, const FFaceAt& F, FGet Get);

#define CAVE_PARAM_F(X) EnvF(#X, VoxelShader::X)
#define CAVE_PARAM_U(X) EnvU(#X, VoxelShader::X)

/** Cells for a length in metres (at least 1). */
static uint CellsFor(const char* Name, double DefaultM)
{
    return (uint)std::max<long>(1, std::lround(EnvD(Name, DefaultM) / VoxelShader::CaveCellM));
}

static void SetupCaves(FPlanet& P)
{
    using namespace VoxelShader;
    // The cave bake (K1's): per padded cell, the bake through the land's warp, then the base.
    const int Side = P.Side();
    const size_t Cells = (size_t)6 * Side * Side;
    GCaveH.assign(Cells, 0.0f); GCaveR.assign(Cells, 0.0f); GCaveF.assign(Cells, 0.0f); GCaveP.assign(Cells, 0.0f);
    ParallelFor(6 * Side, [&](int Row) {
        const int F = Row / Side, k = Row % Side - P.Pad;
        for (int i = 0; i < Side; i++)
        {
            const int j = i - P.Pad;
            double D[3]; TexelDir(P, F, j, k, D);
            double SP[3] = { D[0] * P.SeaRadius, D[1] * P.SeaRadius, D[2] * P.SeaRadius }, Q[3];
            for (int a = 0; a < 3; a++) Q[a] = SP[a] + Evaluate(P.W[a], SP, 0.0) * P.WarpAmp;
            const auto Bk = P.S.VoxelLandBakeSampleDF(DF(Q[0]), DF(Q[1]), DF(Q[2]), true);
            const size_t I = (size_t)F * Side * Side + (size_t)(k + P.Pad) * Side + i;
            double QN[3] = { Q[0], Q[1], Q[2] }; Normalize(QN);
            const FFaceAt FQ = FaceAt(P, QN);
            GCaveH[I] = Bk.Height; GCaveR[I] = Bk.Relief; GCaveF[I] = Bk.Flow;
            GCaveP[I] = (float)BakeLerp(P, FQ, [&](size_t n) { return P.Province[n] / 63.0; });
        }
    });
    // K2a: the real land at each texel centre, band-limited to a cell (the land chain's own
    // footprint rule: the peaks' and hills' large forms kept, the fine detail left out). The
    // bake alone misses the valleys of the peaks and hills layers by hundreds of metres.
    GLandC.assign(Cells, 0.0f);
    ParallelFor(6 * Side, [&](int Row) {
        const int F = Row / Side, k = Row % Side - P.Pad;
        for (int i = 0; i < Side; i++)
        {
            double D[3]; TexelDir(P, F, i - P.Pad, k, D);
            GLandC[(size_t)F * Side * Side + (size_t)(k + P.Pad) * Side + i] = (float)Terms(P, D, P.Cell * EnvD("CAVE_LAND_FOOT", 1.0)).Height;
        }
    });
    const bool bBakeOnly = getenv("CAVE_BAKE_ONLY") != nullptr;
    const std::vector<float>& HMap = bBakeOnly ? GCaveH : GLandC;
    GBase.assign(Cells, 0.0f);
    ParallelFor(6 * Side, [&](int Row) {
        const int F = Row / Side, j0 = Row % Side;
        for (int i = 0; i < Side; i++)
        {
            float Lo = 3e38f;
            for (int dj = -2; dj <= 2; dj++)
                for (int di = -2; di <= 2; di++)
                {
                    if (di * di + dj * dj > 5) continue;
                    const int j = j0 + dj, k = i + di;
                    if (j < 0 || j >= Side || k < 0 || k >= Side) continue;
                    Lo = std::min(Lo, std::max(HMap[(size_t)F * Side * Side + (size_t)j * Side + k], 0.0f));
                }
            GBase[(size_t)F * Side * Side + (size_t)j0 * Side + i] = Lo;
        }
    });
    GCaveWords.assign(2 * Cells, 0u);
    for (size_t I = 0; I < Cells; I++)
    {
        GCaveWords[2 * I] = asuint(HMap[I]);
        GCaveWords[2 * I + 1] = VoxelCavePackWord(GBase[I], GCaveF[I], GCaveR[I], GCaveP[I]);
    }
    CaveBake = GCaveWords.data();
    // The lattice: cave cells of about CAVE_CELL m on the bake's.
    const double BakeCellM = P.Cell * 0.01;
    GM = std::max(6, (int)std::lround(BakeCellM / EnvD("CAVE_CELL", 64.0)));
    CaveCellsPerBake = (uint)GM;
    CaveCellM = (float)(BakeCellM / GM);
    // The karst switch: the province above which KARST_COVERAGE of the land lies.
    GKarstCoverage = EnvD("KARST_COVERAGE", 0.25);
    {
        uint64_t Count[64] = {}, Total = 0;
        for (size_t i = 0; i < GCaveP.size(); i++) if (GCaveH[i] > 0.0f) { Count[std::clamp((int)std::lround(GCaveP[i] * 63.0f), 0, 63)]++; Total++; }
        const double Wanted = GKarstCoverage * (double)Total;
        double Above = 0.0;
        GKarstThreshold = 2.0;
        for (int q = 63; q >= 0; q--)
        {
            const double C = (double)Count[q];
            if (Above + C >= Wanted && C > 0.0) { GKarstThreshold = (q + 0.5 - (Wanted - Above) / C) / 63.0; break; }
            Above += C;
        }
    }
    CaveKarstLo = (float)(GKarstThreshold - 0.03); CaveKarstHi = (float)(GKarstThreshold + 0.03);
    // Lengths in metres -> whole cells.
    CavePassageCells = CellsFor("CavePassageWaveM", 320.0);
    CaveWarpCells = CellsFor("CaveWarpWaveM", 640.0);
    CaveWarpFineCells = CellsFor("CaveWarpFineWaveM", 128.0);
    CaveWidthCells = CellsFor("CaveWidthWaveM", 192.0);
    CaveStyleCells = CellsFor("CaveStyleWaveM", 384.0);
    CaveTiltCells = CellsFor("CaveTiltWaveM", 4000.0);
    CaveWanderCells = CellsFor("CaveWanderWaveM", 384.0);
    CaveWanderRegionCells = CellsFor("CaveWanderRegionWaveM", 2500.0);
    CaveConnectCells = CellsFor("CaveConnectWaveM", 768.0);
    CaveMouthCells = CellsFor("CaveMouthWaveM", 1000.0);
    CaveSystemCells = CellsFor("CaveSystemWaveM", 3000.0);
    CaveCavernCells0 = CellsFor("CaveCavernCellM0", 512.0);
    CaveCavernCells1 = CellsFor("CaveCavernCellM1", 2048.0);
    CaveCavernCells2 = CellsFor("CaveCavernCellM2", 8192.0);
    CaveEntranceCells = CellsFor("CaveEntranceCellM", 1024.0);
    CaveSeaCells = CellsFor("CaveSeaCellM", 512.0);
    CAVE_PARAM_U(CaveOn); CAVE_PARAM_U(CaveSeed); CAVE_PARAM_U(CaveLevelsMax); CAVE_PARAM_U(CaveRoughOctaves);
    CAVE_PARAM_F(CaveKarstLo); CAVE_PARAM_F(CaveKarstHi); CAVE_PARAM_F(CaveReliefLoM); CAVE_PARAM_F(CaveReliefHiM);
    CAVE_PARAM_F(CaveTableShare); CAVE_PARAM_F(CaveFloorClearM); CAVE_PARAM_F(CaveBandDepthM); CAVE_PARAM_F(CaveLevelM); CAVE_PARAM_F(CaveLevelReliefM);
    CAVE_PARAM_F(CaveCanyonShare); CAVE_PARAM_F(CaveCrawlShare); CAVE_PARAM_F(CaveCanyonReliefLoM); CAVE_PARAM_F(CaveCanyonReliefHiM);
    CAVE_PARAM_F(CaveTrunkFlowLo); CAVE_PARAM_F(CaveTrunkFlowHi); CAVE_PARAM_F(CaveTrunkGain); CAVE_PARAM_F(CaveEntranceShare);
    CAVE_PARAM_F(CaveWarpAmount); CAVE_PARAM_F(CaveWarpFineAmount); CAVE_PARAM_F(CavePassageOctave); CAVE_PARAM_F(CavePassageWidthM); CAVE_PARAM_F(CaveMinHalfM); CAVE_PARAM_F(CaveWidthSpread);
    CAVE_PARAM_F(CaveWidthMaxFactor); CAVE_PARAM_F(CaveGradFloor); CAVE_PARAM_F(CaveTubeAspect); CAVE_PARAM_F(CaveFloorFill);
    CAVE_PARAM_F(CaveCrawlWidth); CAVE_PARAM_F(CaveCrawlAspect); CAVE_PARAM_F(CaveCanyonDepth); CAVE_PARAM_F(CaveCanyonWidth);
    CAVE_PARAM_F(CaveTiltM); CAVE_PARAM_F(CaveWanderM); CAVE_PARAM_F(CaveWanderRegionMax); CAVE_PARAM_F(CaveSlopeMax);
    CAVE_PARAM_F(CaveConnectShare); CAVE_PARAM_F(CaveMouthOpenShare); CAVE_PARAM_F(CaveWallIncisionLoM); CAVE_PARAM_F(CaveWallIncisionHiM); CAVE_PARAM_F(CaveWallOpenShare); CAVE_PARAM_F(CaveSystemShare);
    CAVE_PARAM_F(CaveCavernRadius0); CAVE_PARAM_F(CaveCavernRadius1); CAVE_PARAM_F(CaveCavernRadius2);
    CAVE_PARAM_F(CaveCavernShare0); CAVE_PARAM_F(CaveCavernShare1); CAVE_PARAM_F(CaveCavernShare2);
    CAVE_PARAM_F(CaveCavernSquashMin); CAVE_PARAM_F(CaveCavernSquashMax); CAVE_PARAM_F(CaveCavernWarp); CAVE_PARAM_F(CaveCavernBlendM);
    CAVE_PARAM_F(CaveCavernReliefShare); CAVE_PARAM_F(CaveCavernReliefMaxM); CAVE_PARAM_F(CaveRubbleM);
    CAVE_PARAM_F(CaveRampDepthM); CAVE_PARAM_F(CaveRampReliefMaxM); CAVE_PARAM_F(CaveRampSlope); CAVE_PARAM_F(CaveRampHillM); CAVE_PARAM_F(CaveSinkholeRadiusM); CAVE_PARAM_F(CaveSinkholeLobes);
    CAVE_PARAM_F(CaveCoverM); CAVE_PARAM_F(CaveCoverSlope); CAVE_PARAM_F(CaveDeepCellM); CAVE_PARAM_F(CaveDepthM);
    CAVE_PARAM_F(CaveShallowDepthM); CAVE_PARAM_F(CaveBandSlackM); CAVE_PARAM_F(CaveEdgeCells);
    CAVE_PARAM_F(CaveRoughShare); CAVE_PARAM_F(CaveRoughRidge); CAVE_PARAM_F(CaveRidgeWaveM); CAVE_PARAM_F(CaveRoughWave); CAVE_PARAM_F(CaveRoughGain); CAVE_PARAM_F(CaveBeddingM); CAVE_PARAM_F(CaveBeddingWaveM); CAVE_PARAM_F(CaveBlendM);
    CAVE_PARAM_F(CaveSeaShare); CAVE_PARAM_F(CaveSeaCoastM); CAVE_PARAM_F(CaveSeaReliefM); CAVE_PARAM_F(CaveSeaRadiusM);
    CAVE_PARAM_F(CaveSeaTall); CAVE_PARAM_F(CaveSeaZM); CAVE_PARAM_F(CaveSeaFloorM); CAVE_PARAM_F(CaveSeaLengthM);
    CAVE_PARAM_F(CaveSeaRoofM); CAVE_PARAM_F(CaveSeaCoverM);
    // The largest feature: every cave is closed at footprints at or above it.
    CaveMaxRadiusM = std::max({ CaveCavernRadius2 * 1.3f * CaveCavernSquashMax, CaveCavernRadius1 * 1.3f * CaveCavernSquashMax,
        CavePassageWidthM * (1.0f + CaveTrunkGain) * CaveWidthMaxFactor * CaveCrawlAspect, CaveSeaRadiusM * 1.4f, CavePassageWidthM * 2.0f });
}

// ---------------------------------------------------------------------------------------------
// Samples
// ---------------------------------------------------------------------------------------------

static double SeaM(const FPlanet& P) { return P.SeaRadius * 0.01; }

static FFaceAt FaceAt(const FPlanet& P, const double D[3])
{
    int Axis = 0;
    for (int a = 1; a < 3; a++) if (std::fabs(D[a]) > std::fabs(D[Axis])) Axis = a;
    FFaceAt F;
    F.Face = (uint)(Axis * 2 + (D[Axis] < 0 ? 1 : 0));
    const double Den = std::fabs(D[Axis]);
    F.A = D[VoxelShader::VoxelCubeUAxis(F.Face)] / Den;
    F.B = D[VoxelShader::VoxelCubeVAxis(F.Face)] / Den;
    const double S = std::atan(F.A) * 4.0 / M_PI, T = std::atan(F.B) * 4.0 / M_PI;
    F.J = (S + 1.0) * 0.5 * P.N - 0.5;
    F.K = (T + 1.0) * 0.5 * P.N - 0.5;
    return F;
}

template <typename FGet>
static double BakeLerp(const FPlanet& P, const FFaceAt& F, FGet Get)
{
    const int Side = P.Side();
    const int J = (int)std::floor(F.J), K = (int)std::floor(F.K);
    const double FX = F.J - J, FY = F.K - K;
    auto At = [&](int j, int k) { j = std::clamp(j, -P.Pad, P.N + P.Pad - 1); k = std::clamp(k, -P.Pad, P.N + P.Pad - 1);
        return Get((size_t)F.Face * Side * Side + (size_t)(k + P.Pad) * Side + (size_t)(j + P.Pad)); };
    return (At(J, K) * (1 - FX) + At(J + 1, K) * FX) * (1 - FY) + (At(J, K + 1) * (1 - FX) + At(J + 1, K + 1) * FX) * FY;
}

static void TexelDir(const FPlanet& P, int Face, int J, int K, double O[3])
{
    const double S = (J + 0.5) * 2.0 / P.N - 1.0, T = (K + 0.5) * 2.0 / P.N - 1.0;
    const double A = std::tan(S * M_PI / 4), B = std::tan(T * M_PI / 4);
    const uint N = VoxelShader::VoxelCubeNormalAxis(Face), U = VoxelShader::VoxelCubeUAxis(Face), V = VoxelShader::VoxelCubeVAxis(Face);
    O[N] = (Face & 1) ? -1.0 : 1.0; O[U] = A; O[V] = B;
    Normalize(O);
}

/** The direction of a cave-lattice position (texel J's centre at cell J * M + M / 2). */
static void PosDir(const FPlanet& P, uint Face, const FVoxelCavePos& C, double O[3])
{
    const double J = (C.IU + (double)C.FU) / GM - 0.5, K = (C.IV + (double)C.FV) / GM - 0.5;
    const double S = (J + 0.5) * 2.0 / P.N - 1.0, T = (K + 0.5) * 2.0 / P.N - 1.0;
    const uint N = VoxelShader::VoxelCubeNormalAxis(Face), U = VoxelShader::VoxelCubeUAxis(Face), V = VoxelShader::VoxelCubeVAxis(Face);
    O[N] = (Face & 1) ? -1.0 : 1.0; O[U] = std::tan(S * M_PI / 4); O[V] = std::tan(T * M_PI / 4);
    Normalize(O);
}

struct FColumn { double Dir[3]; double Land = 0, Bake = 0; };

static FColumn ColumnAt(const FPlanet& P, const double D[3], double FootM)
{
    FColumn C;
    for (int a = 0; a < 3; a++) C.Dir[a] = D[a];
    const FTerms T = Terms(P, D, FootM * 100.0);
    C.Land = T.Height; C.Bake = T.Bake;
    return C;
}

/** A direction's cave-lattice position (as VoxelCaveSampleDF: texel J's centre at J * M + M / 2). */
static FVoxelCavePos PosOf(const FPlanet& P, const double D[3], uint* OutFace = nullptr)
{
    const FFaceAt F = FaceAt(P, D);
    if (OutFace) *OutFace = F.Face;
    const double JU = (F.J + 0.5) * GM, JV = (F.K + 0.5) * GM;
    const double IU = std::floor(JU), IV = std::floor(JV);
    return VoxelShader::VoxelCavePosMake((int)IU, (int)IV, (float)(JU - IU), (float)(JV - IV));
}

static FVoxelCaveSample SampleAt(const FPlanet& P, const FColumn& Col, double Z, double FootM)
{
    using namespace VoxelShader;
    const FFaceAt F = FaceAt(P, Col.Dir);
    FVoxelCaveSample S;
    S.Face = F.Face;
    const FVoxelCavePos Pos = PosOf(P, Col.Dir);
    S.IU = Pos.IU; S.IV = Pos.IV; S.FU = Pos.FU; S.FV = Pos.FV;
    S.Z = (float)Z;
    const FVoxelLandFaceFrame Fr = VoxelLandFaceFrameAt(F.Face, (float)F.A, (float)F.B);
    const double Scale = (SeaM(P) + Z) * (M_PI / (2.0 * P.N)) / GM;
    S.EU = Fr.TU * (float)Scale;
    S.EV = Fr.TV * (float)Scale;
    S.Up = float3((float)Col.Dir[0], (float)Col.Dir[1], (float)Col.Dir[2]);
    S.Land = (float)Col.Land; S.Bake = (float)Col.Bake; S.Province = 0.0f;
    S.Footprint = (float)FootM;
    return S;
}

static FVoxelCaveMap MapAt(const FPlanet& P, const double D[3])
{
    uint Face = 0;
    const FVoxelCavePos Pos = PosOf(P, D, &Face);
    return VoxelShader::VoxelCaveMapAt(Face, Pos);
}

struct FDensity { float D; float Cave; uint Kind; uint Stage; uint Open; };

static FDensity DensityAt(const FPlanet& P, const FColumn& Col, double Z, double FootM)
{
    const FVoxelCaveSample S = SampleAt(P, Col, Z, FootM);
    const FVoxelCaveResult R = VoxelShader::VoxelCaveDistance(S);
    FDensity Out;
    Out.Cave = R.Distance; Out.Kind = R.Kind; Out.Stage = R.Stage; Out.Open = R.Open;
    Out.D = VoxelShader::VoxelCaveCarve((float)(Z - Col.Land), R.Distance, 1.0f);
    return Out;
}

static void Mul(const double A[3], double S, double O[3]) { for (int a = 0; a < 3; a++) O[a] = A[a] * S; }

static void DirAt(const FPlanet& P, const double C[3], const double E1[3], const double E2[3], double X, double Y, double O[3])
{
    const double R = SeaM(P);
    for (int a = 0; a < 3; a++) O[a] = C[a] + (E1[a] * X + E2[a] * Y) / R;
    Normalize(O);
}

static void Point(const FPlanet& P, const double D[3], double Z, double O[3]) { Mul(D, SeaM(P) + Z, O); }

// ---------------------------------------------------------------------------------------------
// Sites
// ---------------------------------------------------------------------------------------------

struct FSite { double Dir[3]; double Height, Relief, Flow, Province; };

/** Sites: 0 karst valleys (a medium river through karst with relief), 1 cliff coasts, 2 karst
 *  uplands. At least 50 km apart. */
static std::vector<FSite> FindSites(const FPlanet& P, int Which, int Count)
{
    const int Side = P.Side();
    std::vector<std::pair<double, size_t>> Ranked;
    for (int F = 0; F < 6; F++)
        for (int K = 4; K < P.N - 4; K++)
            for (int J = 4; J < P.N - 4; J++)
            {
                const size_t I = (size_t)F * Side * Side + (size_t)(K + P.Pad) * Side + (J + P.Pad);
                const double H = GCaveH[I], R = GCaveR[I], Pv = GCaveP[I], Fl = GCaveF[I];
                double Score = -1;
                if (Which == 0 && Pv > GKarstThreshold + 0.06 && H > 150 && H < 1500 && Fl > 27 && Fl < 31.5 && R > 200) Score = R;
                if (Which == 1 && H > 2 && H < 60 && R > 400)
                {
                    bool bSea = false;
                    for (int d = -1; d <= 1; d += 2) bSea |= GCaveH[I + d] < -5 || GCaveH[I + d * Side] < -5;
                    if (bSea) Score = R;
                }
                if (Which == 2 && Pv > GKarstThreshold + 0.06 && H > 300 && R > 150 && R < 700 && Fl < 26) Score = Pv;
                if (Score > 0) Ranked.push_back({ -Score, I });
            }
    std::sort(Ranked.begin(), Ranked.end());
    std::vector<FSite> Out;
    for (auto& [S, I] : Ranked)
    {
        const int F = (int)(I / ((size_t)Side * Side)), K = (int)((I / Side) % Side) - P.Pad, J = (int)(I % Side) - P.Pad;
        FSite Site;
        TexelDir(P, F, J, K, Site.Dir);
        bool bFar = true;
        for (auto& O : Out) { double Dt = 0; for (int a = 0; a < 3; a++) Dt += O.Dir[a] * Site.Dir[a]; if (Dt > std::cos(50e3 / SeaM(P))) bFar = false; }
        if (!bFar) continue;
        Site.Height = GCaveH[I]; Site.Relief = GCaveR[I]; Site.Flow = GCaveF[I]; Site.Province = GCaveP[I];
        Out.push_back(Site);
        if ((int)Out.size() >= Count) break;
    }
    return Out;
}

// ---------------------------------------------------------------------------------------------
// A local grid of columns: Px x Px over WidthM.
// ---------------------------------------------------------------------------------------------

struct FGrid
{
    double C[3], E1[3], E2[3];
    double Width = 0, Pix = 0; int Px = 0;
    std::vector<FColumn> Cols;
    const FColumn& At(int x, int y) const { return Cols[(size_t)y * Px + x]; }
};

static FGrid MakeGrid(const FPlanet& P, const double C[3], double WidthM, int Px, double FootM)
{
    FGrid G;
    for (int a = 0; a < 3; a++) G.C[a] = C[a];
    Frame(G.C, G.E1, G.E2);
    G.Width = WidthM; G.Px = Px; G.Pix = WidthM / Px;
    G.Cols.resize((size_t)Px * Px);
    ParallelFor(Px, [&](int y) {
        for (int x = 0; x < Px; x++)
        {
            double D[3];
            DirAt(P, G.C, G.E1, G.E2, (x + 0.5) * G.Pix - 0.5 * WidthM, (y + 0.5) * G.Pix - 0.5 * WidthM, D);
            G.Cols[(size_t)y * Px + x] = ColumnAt(P, D, FootM);
        }
    });
    return G;
}

static FColumn GridColumn(const FPlanet& P, const FGrid& G, const double D[3])
{
    double Dc = 0, X = 0, Y = 0;
    for (int a = 0; a < 3; a++) { Dc += D[a] * G.C[a]; X += D[a] * G.E1[a]; Y += D[a] * G.E2[a]; }
    X = X / Dc * SeaM(P); Y = Y / Dc * SeaM(P);
    const double GX = std::clamp((X + 0.5 * G.Width) / G.Pix - 0.5, 0.0, G.Px - 1.001), GY = std::clamp((Y + 0.5 * G.Width) / G.Pix - 0.5, 0.0, G.Px - 1.001);
    const int IX = (int)GX, IY = (int)GY;
    const double FX = GX - IX, FY = GY - IY;
    const FColumn& A = G.At(IX, IY); const FColumn& B = G.At(IX + 1, IY); const FColumn& C = G.At(IX, IY + 1); const FColumn& E = G.At(IX + 1, IY + 1);
    FColumn O;
    for (int a = 0; a < 3; a++) O.Dir[a] = D[a];
    auto L = [&](double a, double b, double c, double e) { return (a * (1 - FX) + b * FX) * (1 - FY) + (c * (1 - FX) + e * FX) * FY; };
    O.Land = L(A.Land, B.Land, C.Land, E.Land); O.Bake = L(A.Bake, B.Bake, C.Bake, E.Bake);
    return O;
}

static FDensity DensityGrid(const FPlanet& P, const FGrid& G, const double X[3], double FootM)
{
    const double R = std::sqrt(X[0] * X[0] + X[1] * X[1] + X[2] * X[2]);
    double D[3] = { X[0] / R, X[1] / R, X[2] / R };
    return DensityAt(P, GridColumn(P, G, D), R - SeaM(P), FootM);
}

// ---------------------------------------------------------------------------------------------
// Images
// ---------------------------------------------------------------------------------------------

static float3 KindColour(uint Kind)
{
    switch (Kind)
    {
    case 1: return float3(0.15f, 0.35f, 0.90f);   // tube: blue
    case 2: return float3(0.10f, 0.75f, 0.85f);   // crawl: cyan
    case 3: return float3(0.45f, 0.25f, 0.85f);   // canyon: violet
    case 4: return float3(0.98f, 0.62f, 0.10f);   // connector: orange
    case 5: return float3(0.95f, 0.45f, 0.75f);   // cavern S: pink
    case 6: return float3(0.88f, 0.20f, 0.62f);   // cavern M: magenta
    case 7: return float3(0.70f, 0.05f, 0.40f);   // cavern L: deep magenta
    case 8: return float3(0.98f, 0.15f, 0.10f);   // sinkhole: red
    case 9: return float3(0.98f, 0.85f, 0.15f);   // ramp: yellow
    case 10: return float3(0.10f, 0.82f, 0.35f);  // sea cave: green
    default: return float3(0.5f, 0.5f, 0.5f);
    }
}

static void SavePPM(const std::string& Name, int W, int H, const std::vector<float3>& Px)
{
    WritePPM(Name, W, H, Px);
    printf("  wrote %s (%d x %d)\n", Name.c_str(), W, H);
}

/** A vertical section WidthM long along E (unit tangent at C), ZLo..ZHi m about sea level. */
static void Section(const FPlanet& P, const std::string& Name, const double C[3], const double E[3], double WidthM, double ZLo, double ZHi, int W, int H, double FootM)
{
    std::vector<float3> Img((size_t)W * H);
    ParallelFor(W, [&](int x) {
        double D[3];
        for (int a = 0; a < 3; a++) D[a] = C[a] + E[a] * (((x + 0.5) / W - 0.5) * WidthM) / SeaM(P);
        Normalize(D);
        const FColumn Col = ColumnAt(P, D, FootM);
        const FVoxelCaveMap Map = MapAt(P, D);
        const double Px = (ZHi - ZLo) / H;
        for (int y = 0; y < H; y++)
        {
            const double Z = ZHi - (y + 0.5) * Px;
            const FDensity Ds = DensityAt(P, Col, Z, FootM);
            float3 Cl;
            if (Ds.D > 0.0f)
            {
                if (Z > Col.Land) Cl = Z < 0 ? float3(0.15f, 0.35f, 0.65f) : float3(0.80f, 0.88f, 0.96f);
                else { Cl = KindColour(Ds.Kind); if (Z < 0) Cl = Cl * 0.6f + float3(0.0f, 0.1f, 0.35f); }
            }
            else
            {
                const float Shade = (float)std::clamp(1.0 - (Col.Land - Z) / 1500.0, 0.3, 1.0);
                const float Cov = Map.Coverage;
                Cl = (float3(0.50f, 0.47f, 0.44f) * (1.0f - Cov) + float3(0.72f, 0.68f, 0.58f) * Cov) * Shade;
                for (uint L = 0; L < VoxelShader::CaveLevelsMax; L++)
                    if ((double)L < Map.Levels && std::fabs(Z - (Map.Table + L * VoxelShader::CaveLevelM)) < 0.5 * Px) Cl = float3(0.25f, 0.55f, 0.95f);
            }
            if (std::fabs(Z) < 0.5 * Px) Cl = float3(0.0f, 0.15f, 0.55f);
            Img[(size_t)y * W + x] = Cl;
        }
    });
    SavePPM(Name, W, H, Img);
}

/** A plan view of level Level (its band: the level's base +- the offset's reach), or of every
 *  level (Level < 0): the shallowest cave's kind, darker deeper; openings of the surface red. */
static void Plan(const FPlanet& P, const std::string& Name, const FGrid& G, double FootM, double ZStep, int Level)
{
    const int Px = G.Px;
    std::vector<float3> Img((size_t)Px * Px);
    ParallelFor(Px, [&](int y) {
        for (int x = 0; x < Px; x++)
        {
            const FColumn& Col = G.At(x, y);
            const FVoxelCaveMap Map = MapAt(P, Col.Dir);
            const double HX = G.At(std::min(x + 1, Px - 1), y).Land - G.At(std::max(x - 1, 0), y).Land;
            const double HY = G.At(x, std::min(y + 1, Px - 1)).Land - G.At(x, std::max(y - 1, 0)).Land;
            const double Sl = std::clamp(0.7 + (HX - HY) / (4.0 * G.Pix), 0.2, 1.2);
            float3 Cl = Col.Land < 0 ? float3(0.2f, 0.35f, 0.6f) : (float3(0.60f, 0.67f, 0.50f) * (1.0f - Map.Coverage) + float3(0.85f, 0.82f, 0.74f) * Map.Coverage);
            Cl = Cl * (float)Sl;
            const FDensity Top = DensityAt(P, Col, Col.Land - 0.7, FootM);
            if (Top.D > 0 && Top.Cave < 1e8f) { Img[(size_t)y * Px + x] = float3(1.0f, 0.1f, 0.05f); continue; }
            uint PlanFace = 0;
            const FVoxelCavePos PlanPos = PosOf(P, Col.Dir, &PlanFace);
            const double Tilt = Level >= 0 ? VoxelShader::VoxelCaveLevelOffset(PlanPos, (uint)Level).V : 0.0;
            const double Reach = 0.5 * VoxelShader::CaveLevelM;
            const double Base = Map.Table + std::max(Level, 0) * VoxelShader::CaveLevelM + Tilt;
            const double ZTop = Level >= 0 ? std::min(Col.Land - 2.0, Base + Reach) : Col.Land - 2.0;
            const double ZBot = Level >= 0 ? Base - Reach : Col.Land - 700.0;
            for (double Z = ZTop; Z > ZBot && Z > -6.0; Z -= ZStep)
            {
                const FDensity Ds = DensityAt(P, Col, Z, FootM);
                if (Ds.Stage == 0 && Level < 0) break;
                if (Ds.D > 0)
                {
                    const float Deep = (float)std::clamp((Col.Land - Z) / 400.0, 0.0, 1.0);
                    Cl = KindColour(Ds.Kind) * (1.0f - 0.6f * Deep) + Cl * 0.12f;
                    break;
                }
            }
            Img[(size_t)y * Px + x] = Cl;
        }
    });
    SavePPM(Name, Px, Px, Img);
}

/** A ray-marched view through a grid: camera at Eye (m from the centre) looking along Fwd. */
static void March(const FPlanet& P, const std::string& Name, const FGrid& G, const double Eye[3], const double Fwd[3], double FovDeg, int W, int H, double FootM, double MaxDist, bool bHeadlight)
{
    double Up[3]; { const double R = std::sqrt(Eye[0] * Eye[0] + Eye[1] * Eye[1] + Eye[2] * Eye[2]); for (int a = 0; a < 3; a++) Up[a] = Eye[a] / R; }
    double F[3] = { Fwd[0], Fwd[1], Fwd[2] }; Normalize(F);
    double Rt[3] = { F[1] * Up[2] - F[2] * Up[1], F[2] * Up[0] - F[0] * Up[2], F[0] * Up[1] - F[1] * Up[0] }; Normalize(Rt);
    double U[3] = { Rt[1] * F[2] - Rt[2] * F[1], Rt[2] * F[0] - Rt[0] * F[2], Rt[0] * F[1] - Rt[1] * F[0] };
    const double T = std::tan(FovDeg * M_PI / 360.0);
    double Sun[3]; for (int a = 0; a < 3; a++) Sun[a] = Up[a] * 0.8 + Rt[a] * 0.45 + F[a] * 0.2; Normalize(Sun);
    std::vector<float3> Img((size_t)W * H);
    ParallelFor(H, [&](int y) {
        for (int x = 0; x < W; x++)
        {
            const double SX = ((x + 0.5) / W * 2 - 1) * T, SY = (1 - (y + 0.5) / H * 2) * T * H / W;
            double Dir[3]; for (int a = 0; a < 3; a++) Dir[a] = F[a] + Rt[a] * SX + U[a] * SY; Normalize(Dir);
            double Tt = 0.05; bool bHit = false; FDensity Last{};
            double X[3];
            for (int i = 0; i < 900 && Tt < MaxDist; i++)
            {
                for (int a = 0; a < 3; a++) X[a] = Eye[a] + Dir[a] * Tt;
                Last = DensityGrid(P, G, X, FootM);
                if (Last.D < 0.02 * (1.0 + Tt * 0.002)) { bHit = true; break; }
                Tt += std::max(Last.D * 0.32, 0.03 + Tt * 0.0005);
            }
            float3 Cl;
            double Ux = 0; for (int a = 0; a < 3; a++) Ux += Dir[a] * Up[a];
            const float3 Sky = float3(0.62f, 0.75f, 0.92f) * (float)(0.8 + 0.2 * std::max(Ux, 0.0));
            if (!bHit) Cl = bHeadlight ? float3(0.0f, 0.0f, 0.0f) : Sky;
            else
            {
                double N[3]; const double Hd = std::max(0.08, Tt * 0.002);
                for (int a = 0; a < 3; a++)
                {
                    double A1[3] = { X[0], X[1], X[2] }, A2[3] = { X[0], X[1], X[2] };
                    A1[a] += Hd; A2[a] -= Hd;
                    N[a] = DensityGrid(P, G, A1, FootM).D - DensityGrid(P, G, A2, FootM).D;
                }
                Normalize(N);
                const bool bCave = Last.Cave < 0.5f + (float)Hd;
                double NU = 0, NS = 0, NV = 0; for (int a = 0; a < 3; a++) { NU += N[a] * Up[a]; NS += N[a] * Sun[a]; NV -= N[a] * Dir[a]; }
                float3 Albedo = bCave ? float3(0.62f, 0.57f, 0.50f) : (NU > 0.75 ? float3(0.42f, 0.52f, 0.30f) : float3(0.56f, 0.53f, 0.48f));
                const double Zp = std::sqrt(X[0] * X[0] + X[1] * X[1] + X[2] * X[2]) - SeaM(P);
                if (Zp < 0.3) Albedo = float3(0.25f, 0.35f, 0.55f);
                double Light;
                if (bHeadlight) Light = (0.10 + 0.90 * std::max(NV, 0.0)) * std::min(1.0, 2500.0 / (Tt * Tt + 60.0));
                else
                {
                    double Sh = 1.0, St = 0.5;
                    for (int s = 0; s < 48 && St < 300 && NS > 0; s++)
                    {
                        double Y[3]; for (int a = 0; a < 3; a++) Y[a] = X[a] + N[a] * 0.1 + Sun[a] * St;
                        const float Dd = DensityGrid(P, G, Y, FootM).D;
                        if (Dd < 0.05f) { Sh = 0.0; break; }
                        Sh = std::min(Sh, 8.0 * Dd / St);
                        St += std::max((double)Dd * 0.4, 0.2);
                    }
                    Light = 0.22 + 0.15 * NU + 0.75 * std::max(NS, 0.0) * std::clamp(Sh, 0.0, 1.0);
                }
                Cl = Albedo * (float)Light;
                if (!bHeadlight) { const float Fog = (float)(1.0 - std::exp(-Tt / 6000.0)); Cl = Cl * (1.0f - Fog) + Sky * Fog; }
            }
            Img[(size_t)y * W + x] = Cl;
        }
    });
    SavePPM(Name, W, H, Img);
}

/** The cave map around a site: coverage (grey), the style mix (red canyon, cyan crawl, blue tube),
 *  the levels (1 dark .. 3 bright), the sea-cliff measure (green). */
static void MapImages(const FPlanet& P, const std::string& Name, const double C[3], double WidthM, int Px)
{
    double E1[3], E2[3]; Frame(C, E1, E2);
    std::vector<float3> Cov((size_t)Px * Px), Sty((size_t)Px * Px), Lev((size_t)Px * Px);
    ParallelFor(Px, [&](int y) {
        for (int x = 0; x < Px; x++)
        {
            double D[3]; DirAt(P, C, E1, E2, (x + 0.5) * WidthM / Px - 0.5 * WidthM, (y + 0.5) * WidthM / Px - 0.5 * WidthM, D);
            const FVoxelCaveMap M = MapAt(P, D);
            const size_t I = (size_t)y * Px + x;
            const float Sea = M.Height < 0 ? 1.0f : 0.0f;
            Cov[I] = float3(M.Coverage, M.Coverage, M.Coverage) * (1.0f - Sea) + float3(0.1f, 0.2f, 0.45f) * Sea + float3(0.0f, M.SeaCliff, 0.0f);
            const float Tube = std::max(1.0f - M.Crawl - M.Canyon * (1.0f - M.Crawl), 0.0f);
            Sty[I] = (float3(M.Canyon, 0.0f, 0.0f) + float3(0.0f, M.Crawl, M.Crawl) + float3(0.0f, 0.0f, Tube)) * (0.25f + 0.75f * M.Coverage) * (1.0f - Sea);
            const float L = (M.Levels - 1.0f) / std::max(1.0f, (float)VoxelShader::CaveLevelsMax - 1.0f);
            Lev[I] = float3(0.2f + 0.8f * L, 0.2f + 0.6f * L, 0.3f) * M.Coverage * (1.0f - Sea) + float3(0.1f, 0.2f, 0.45f) * Sea;
        }
    });
    SavePPM(Name + "_coverage.ppm", Px, Px, Cov);
    SavePPM(Name + "_style.ppm", Px, Px, Sty);
    SavePPM(Name + "_levels.ppm", Px, Px, Lev);
}

// ---------------------------------------------------------------------------------------------
// Openings, sites, reach
// ---------------------------------------------------------------------------------------------

struct FMouthStats { int Components = 0; double CoveredKm2 = 0, AreaKm2 = 0; std::map<uint, int> ByKind; int OpenTexels = 0; std::vector<std::pair<int, int>> Centres; };

static FMouthStats CountMouths(const FPlanet& P, const FGrid& G, double FootM)
{
    const int Px = G.Px;
    std::vector<uint8_t> Mask((size_t)Px * Px, 0), KindOf((size_t)Px * Px, 0);
    std::atomic<int> Covered{ 0 };
    ParallelFor(Px, [&](int y) {
        for (int x = 0; x < Px; x++)
        {
            const FColumn& Col = G.At(x, y);
            if (MapAt(P, Col.Dir).Coverage > 0.3f && Col.Land > 0) Covered++;
            if (Col.Land <= 0.2) continue;
            const double HX = (G.At(std::min(x + 1, Px - 1), y).Land - G.At(std::max(x - 1, 0), y).Land) / (2 * G.Pix);
            const double HY = (G.At(x, std::min(y + 1, Px - 1)).Land - G.At(x, std::max(y - 1, 0)).Land) / (2 * G.Pix);
            const double NL = std::sqrt(1 + HX * HX + HY * HY);
            double Dd[3]; DirAt(P, G.C, G.E1, G.E2, (x + 0.5) * G.Pix - 0.5 * G.Width + 0.7 * HX / NL, (y + 0.5) * G.Pix - 0.5 * G.Width + 0.7 * HY / NL, Dd);
            const FColumn Cn = GridColumn(P, G, Dd);
            const FDensity D = DensityAt(P, Cn, Col.Land - 0.7 / NL, FootM);
            if (D.D > 0) { Mask[(size_t)y * Px + x] = 1; KindOf[(size_t)y * Px + x] = (uint8_t)D.Kind; }
        }
    });
    FMouthStats S;
    S.AreaKm2 = (G.Width * G.Width) * 1e-6;
    S.CoveredKm2 = Covered * G.Pix * G.Pix * 1e-6;
    std::vector<int> Label((size_t)Px * Px, -1);
    for (int i = 0; i < Px * Px; i++)
    {
        if (!Mask[i]) continue;
        S.OpenTexels++;
        if (Label[i] >= 0) continue;
        std::vector<int> Stack = { i }; Label[i] = S.Components;
        std::map<uint, int> Kinds; long SX = 0, SY = 0, N = 0;
        while (!Stack.empty())
        {
            const int k = Stack.back(); Stack.pop_back();
            Kinds[KindOf[k]]++;
            const int x = k % Px, y = k / Px; SX += x; SY += y; N++;
            for (int dy = -1; dy <= 1; dy++) for (int dx = -1; dx <= 1; dx++)
            {
                const int X = x + dx, Y = y + dy;
                if (X < 0 || Y < 0 || X >= Px || Y >= Px) continue;
                const int n = Y * Px + X;
                if (Mask[n] && Label[n] < 0) { Label[n] = S.Components; Stack.push_back(n); }
            }
        }
        uint Best = 0; int BestN = -1; for (auto& [K, Nk] : Kinds) if (Nk > BestN) { BestN = Nk; Best = K; }
        S.ByKind[Best]++;
        S.Centres.push_back({ (int)(SX / N), (int)(SY / N) });
        S.Components++;
    }
    return S;
}

/** Every cavern site (all tiers) and entrance site of the cells within RadiusM of C. */
struct FFoundCavern { uint Tier; VoxelShader::FVoxelCaveCavernSite Site; uint Face; };
struct FFoundEntrance { VoxelShader::FVoxelCaveEntranceSite Site; uint Face; };

static void FindCellSites(const FPlanet& P, const double C[3], double RadiusM, std::vector<FFoundCavern>* Caverns, std::vector<FFoundEntrance>* Entrances)
{
    using namespace VoxelShader;
    uint Face = 0;
    const FVoxelCavePos Ctr = PosOf(P, C, &Face);
    const int R = (int)std::ceil(RadiusM / CaveCellM);
    std::mutex Mx;
    if (Caverns)
        for (uint Tier = 0; Tier < 3; Tier++)
        {
            const int L = VoxelCaveCavernCells(Tier);
            const int CI0 = VoxelCaveFloorDiv(Ctr.IU - R, L), CI1 = VoxelCaveFloorDiv(Ctr.IU + R, L);
            const int CJ0 = VoxelCaveFloorDiv(Ctr.IV - R, L), CJ1 = VoxelCaveFloorDiv(Ctr.IV + R, L);
            const int NI = CI1 - CI0 + 1;
            ParallelFor(NI * (CJ1 - CJ0 + 1), [&](int k) {
                const int CI = CI0 + k % NI, CJ = CJ0 + k / NI;
                const FVoxelCaveCavernSite S = VoxelCaveCavernSiteAt(Face, CI, CJ, Tier);
                if (!S.Valid) return;
                std::lock_guard<std::mutex> Lk(Mx); Caverns->push_back({ Tier, S, Face });
            });
        }
    if (Entrances)
    {
        const int L = (int)CaveEntranceCells;
        const int CI0 = VoxelCaveFloorDiv(Ctr.IU - R, L), CI1 = VoxelCaveFloorDiv(Ctr.IU + R, L);
        const int CJ0 = VoxelCaveFloorDiv(Ctr.IV - R, L), CJ1 = VoxelCaveFloorDiv(Ctr.IV + R, L);
        const int NI = CI1 - CI0 + 1;
        ParallelFor(NI * (CJ1 - CJ0 + 1), [&](int k) {
            const int CI = CI0 + k % NI, CJ = CJ0 + k / NI;
            const FVoxelCaveEntranceSite S = VoxelCaveEntranceSiteAt(Face, CI, CJ);
            if (!S.Valid) return;
            std::lock_guard<std::mutex> Lk(Mx); Entrances->push_back({ S, Face });
        });
    }
}

/** A point inside a cave of kind Kind (0: any) near C: (direction, altitude). */
static bool FindInside(const FPlanet& P, const double C[3], double SearchM, double Want, double Out[3], double* OutZ, uint Kind, int Seed)
{
    std::mt19937 Rng(Seed);
    std::uniform_real_distribution<double> U(-1, 1);
    double E1[3], E2[3]; Frame(C, E1, E2);
    for (int i = 0; i < 80000; i++)
    {
        double D[3]; DirAt(P, C, E1, E2, U(Rng) * SearchM, U(Rng) * SearchM, D);
        const FVoxelCaveMap M = MapAt(P, D);
        if (M.Coverage < 0.4f) continue;
        const double Z = M.Table + (U(Rng) * 0.5 + 0.5) * VoxelShader::CaveLevelM * std::max(1.0, (double)std::floor(M.Levels)) + U(Rng) * 10.0;
        const FColumn Col = ColumnAt(P, D, P.Finest * 0.01);
        if (Col.Land - Z < 30) continue;
        const FDensity Ds = DensityAt(P, Col, Z, P.Finest * 0.01);
        if (Ds.Cave < -Want && (Kind == 0 || Ds.Kind == Kind))
        {
            for (int a = 0; a < 3; a++) Out[a] = D[a];
            *OutZ = Z;
            return true;
        }
    }
    return false;
}

// ---------------------------------------------------------------------------------------------
// The brick tree (FVoxelBrickTerrain's descent, reduced to a box around the camera)
// ---------------------------------------------------------------------------------------------

struct FBrickCount { std::vector<int> Wanted, Surface; std::vector<int64_t> Samples; };

static FBrickCount Bricks(const FPlanet& P, const double Cam[3], int Top, double BoxM, int CellsPerBrick, double Factor, double Slope, bool bCaves)
{
    const double Finest = P.Finest * 0.01;
    const double Root = (P.R + P.NA) * 1.05 * 0.01;
    FBrickCount Out;
    Out.Wanted.assign(Top + 1, 0); Out.Surface.assign(Top + 1, 0); Out.Samples.assign(Top + 1, 0);
    auto Density = [&](const double X[3], double FootM, double CaveFoot) {
        const double R = std::sqrt(X[0] * X[0] + X[1] * X[1] + X[2] * X[2]);
        double D[3] = { X[0] / R, X[1] / R, X[2] / R };
        const FColumn Col = ColumnAt(P, D, FootM);
        if (!bCaves) return (float)(R - SeaM(P) - Col.Land);
        const FVoxelCaveResult Cv = VoxelShader::VoxelCaveDistance(SampleAt(P, Col, R - SeaM(P), CaveFoot));
        return VoxelShader::VoxelCaveCarve((float)(R - SeaM(P) - Col.Land), Cv.Distance, 1.0f);
    };
    struct FKey { int L; int64_t X, Y, Z; };
    std::vector<FKey> Level;
    {
        const double B = Finest * (1 << Top) * CellsPerBrick;
        int64_t Lo[3], Hi[3];
        for (int a = 0; a < 3; a++) { Lo[a] = (int64_t)std::floor((Cam[a] - BoxM + Root) / B); Hi[a] = (int64_t)std::floor((Cam[a] + BoxM + Root) / B); }
        for (int64_t z = Lo[2]; z <= Hi[2]; z++) for (int64_t y = Lo[1]; y <= Hi[1]; y++) for (int64_t x = Lo[0]; x <= Hi[0]; x++) Level.push_back({ Top, x, y, z });
    }
    while (!Level.empty())
    {
        const int L = Level[0].L;
        const double C = Finest * (1 << L), B = C * CellsPerBrick;
        std::vector<uint8_t> Visit(Level.size(), 0), Surf(Level.size(), 0);
        std::atomic<int64_t> Samples{ 0 };
        ParallelFor((int)Level.size(), [&](int i) {
            const FKey& K = Level[i];
            const double Min[3] = { K.X * B - Root, K.Y * B - Root, K.Z * B - Root };
            double Ctr[3]; for (int a = 0; a < 3; a++) Ctr[a] = Min[a] - 2 * C + 0.5 * (B + 3 * C);
            const double Rad = std::sqrt(3.0) * 0.5 * (B + 3 * C);
            double Dist2 = 0;
            for (int a = 0; a < 3; a++) { const double Dd = std::max({ Min[a] - Cam[a], 0.0, Cam[a] - (Min[a] + B) }); Dist2 += Dd * Dd; }
            const bool bSplit = L > 0 && std::sqrt(Dist2) < Factor * B;
            const float D = Density(Ctr, C, bSplit ? Finest : C);
            Samples++;
            if (std::fabs(D) > Slope * Rad) return;
            if (bSplit) { Visit[i] = 2; return; }
            Visit[i] = 1;
            const int NB = 4; const double SB = B / NB;
            for (int bz = 0; bz < NB; bz++) for (int by = 0; by < NB; by++) for (int bx = 0; bx < NB; bx++)
            {
                double Q[3] = { Min[0] + (bx + 0.5) * SB, Min[1] + (by + 0.5) * SB, Min[2] + (bz + 0.5) * SB };
                const float Dq = Density(Q, C, C);
                Samples++;
                if (std::fabs(Dq) > Slope * std::sqrt(3.0) * 0.5 * SB) continue;
                for (int s = 0; s < 8; s++)
                {
                    double R2[3] = { Q[0] + ((s & 1) ? 0.25 : -0.25) * SB, Q[1] + ((s & 2) ? 0.25 : -0.25) * SB, Q[2] + ((s & 4) ? 0.25 : -0.25) * SB };
                    const float Dr = Density(R2, C, C);
                    Samples++;
                    if (std::fabs(Dr) <= Slope * std::sqrt(3.0) * 0.25 * SB) { Surf[i] = 1; return; }
                }
            }
        });
        std::vector<FKey> Next;
        for (size_t i = 0; i < Level.size(); i++)
        {
            if (Visit[i] == 1) { Out.Wanted[L]++; Out.Surface[L] += Surf[i]; }
            if (Visit[i] == 2)
                for (int c = 0; c < 8; c++) Next.push_back({ L - 1, Level[i].X * 2 + (c & 1), Level[i].Y * 2 + ((c >> 1) & 1), Level[i].Z * 2 + ((c >> 2) & 1) });
        }
        Out.Samples[L] = Samples;
        Level.swap(Next);
    }
    return Out;
}

// ---------------------------------------------------------------------------------------------

static void PrintParams()
{
    using namespace VoxelShader;
    printf("caves (K2a): cell %.1f m (%u per bake cell); up to %u levels %.0f m apart from the water table (share %.2f, at most %.0f m under the bake), +1 level per %.0f m of relief\n",
        CaveCellM, CaveCellsPerBake, CaveLevelsMax, CaveLevelM, CaveTableShare, CaveBandDepthM, CaveLevelReliefM);
    printf("  karst above province %.3f (%.0f%% of the land), coverage with relief %.0f..%.0f m\n", GKarstThreshold, 100 * GKarstCoverage, CaveReliefLoM, CaveReliefHiM);
    printf("  passages: noise %u cells (%.0f m) + octave %.2f, warp %u cells x %.2f, fine warp %u cells x %.2f; half-width %.1f m (spread %.2f, x%.1f max, trunks x%.1f); gradient floor %.2f\n",
        CavePassageCells, CavePassageCells * CaveCellM, CavePassageOctave, CaveWarpCells, CaveWarpAmount, CaveWarpFineCells, CaveWarpFineAmount, CavePassageWidthM, CaveWidthSpread, CaveWidthMaxFactor, 1 + CaveTrunkGain, CaveGradFloor);
    printf("  sections: tube aspect %.2f (floor %.2f), crawl x%.1f wide x%.2f tall (share %.2f), canyon %.1f deep %.2f wide (share %.2f at relief %.0f..%.0f m)\n",
        CaveTubeAspect, CaveFloorFill, CaveCrawlWidth, CaveCrawlAspect, CaveCrawlShare, CaveCanyonDepth, CaveCanyonWidth, CaveCanyonShare, CaveCanyonReliefLoM, CaveCanyonReliefHiM);
    printf("  altitude: tilt %.0f m at %.0f m, wander %.0f m at %.0f m (x0.25..x%.1f by region at %.0f m), slope cap %.2f\n",
        CaveTiltM, CaveTiltCells * CaveCellM, CaveWanderM, CaveWanderCells * CaveCellM, CaveWanderRegionMax, CaveWanderRegionCells * CaveCellM, CaveSlopeMax);
    printf("  connectors %.2f at %.0f m; mouths open over %.0f%% at %.0f m (%.0f%% in valley walls cut %.0f..%.0f m under the map height); cover %.0f m (slope %.2f)\n",
        CaveConnectShare, CaveConnectCells * CaveCellM, 100 * CaveMouthOpenShare, CaveMouthCells * CaveCellM, 100 * CaveWallOpenShare, CaveWallIncisionLoM, CaveWallIncisionHiM, CaveCoverM, CaveCoverSlope);
    printf("  caverns: S r %.0f m per %.0f m cell (%.2f), M r %.0f m per %.0f m (%.2f), L r %.0f m per %.0f m (%.2f); height x%.2f..%.2f, warp %.2f\n",
        CaveCavernRadius0, CaveCavernCells0 * CaveCellM, CaveCavernShare0, CaveCavernRadius1, CaveCavernCells1 * CaveCellM, CaveCavernShare1,
        CaveCavernRadius2, CaveCavernCells2 * CaveCellM, CaveCavernShare2, CaveCavernSquashMin, CaveCavernSquashMax, CaveCavernWarp);
    printf("  entrances: one per %.0f m cell (share %.2f), ramps under %.0f m of rock (slope %.2f), sinkholes to r %.0f m\n",
        CaveEntranceCells * CaveCellM, CaveEntranceShare, CaveRampDepthM, CaveRampSlope, CaveSinkholeRadiusM);
    printf("  sea caves: one per %.0f m cell (share %.2f) at |h| < %.0f m, relief > %.0f m: r %.1f m x%.1f tall, %.0f m each way, floor %.1f m\n",
        CaveSeaCells * CaveCellM, CaveSeaShare, CaveSeaCoastM, CaveSeaReliefM, CaveSeaRadiusM, CaveSeaTall, CaveSeaLengthM, CaveSeaFloorM);
    printf("  detail %.2f of the size (%u octaves, gain %.2f), bedding %.2f m at %.1f m; blend %.1f m; closed from %.0f m cells\n",
        CaveRoughShare, CaveRoughOctaves, CaveRoughGain, CaveBeddingM, CaveBeddingWaveM, CaveBlendM, CaveMaxRadiusM);
}

/** A cavern's long axis (unit, planet frame): the face's u direction at C turned by Yaw (as
 *  VoxelCaveCavern takes it). */
static void CavernAxis(const FPlanet& P, uint Face, const FVoxelCavePos& C, double Yaw, double O[3])
{
    double D0[3], D1[3];
    PosDir(P, Face, C, D0);
    PosDir(P, Face, VoxelShader::VoxelCavePosAdd(C, 1.0f, 0.0f), D1);
    double A0[3]; double Dt = 0;
    for (int a = 0; a < 3; a++) A0[a] = D1[a] - D0[a];
    for (int a = 0; a < 3; a++) Dt += A0[a] * D0[a];
    for (int a = 0; a < 3; a++) A0[a] -= D0[a] * Dt;
    Normalize(A0);
    const double A1[3] = { D0[1] * A0[2] - D0[2] * A0[1], D0[2] * A0[0] - D0[0] * A0[2], D0[0] * A0[1] - D0[1] * A0[0] };
    for (int a = 0; a < 3; a++) O[a] = A0[a] * std::cos(Yaw) + A1[a] * std::sin(Yaw);
    Normalize(O);
}

/** The point within SearchM of D most inside a cave system with full coverage (the views'
 *  centre: a site can fall in the rock between systems). */
static void SystemCentre(const FPlanet& P, const double D[3], double SearchM, double O[3])
{
    double E1[3], E2[3]; Frame(D, E1, E2);
    double Best = -1;
    for (int a = 0; a < 3; a++) O[a] = D[a];
    for (int y = -20; y <= 20; y++) for (int x = -20; x <= 20; x++)
    {
        // The system's mass within ~1.2 km (the mask saturates: a point score finds an edge).
        double Q[3]; DirAt(P, D, E1, E2, x * SearchM / 20, y * SearchM / 20, Q);
        double QE1[3], QE2[3]; Frame(Q, QE1, QE2);
        double Score = -1e-9 * (x * x + y * y);
        for (int b = -2; b <= 2; b++) for (int a = -2; a <= 2; a++)
        {
            double R[3]; DirAt(P, Q, QE1, QE2, a * 600.0, b * 600.0, R);
            uint Face = 0;
            const FVoxelCavePos Pos = PosOf(P, R, &Face);
            const FVoxelCaveMap M = VoxelShader::VoxelCaveMapAt(Face, Pos);
            // Levels under the land (not a valley floor below them).
            const double Land = (a == 0 && b == 0) ? ColumnAt(P, R, 30.0).Land : M.Height;
            const double Under = std::clamp((Land - M.Table - 20.0) / 40.0, 0.0, 1.0);
            Score += VoxelShader::VoxelCaveSystemAt(Pos) * M.Coverage * Under * (a == 0 && b == 0 ? 4.0 : 1.0);
        }
        if (Score > Best) { Best = Score; for (int a = 0; a < 3; a++) O[a] = Q[a]; }
    }
}

static void Tangent(const double At[3], const double Toward[3], double O[3])
{
    double Dt = 0; for (int a = 0; a < 3; a++) Dt += Toward[a] * At[a];
    for (int a = 0; a < 3; a++) O[a] = Toward[a] - At[a] * Dt;
    Normalize(O);
}

int main(int argc, char** argv)
{
    if (argc < 5) { printf("usage: cave2_harness Tag N RadiusM info|map|views|sites|mouths|reach|slope|cost|bricks|engine\n"); return 1; }
    const std::string Tag = argv[1], Mode = argv[4];
    FPlanet P;
    Load(P, Tag, atoi(argv[2]), atof(argv[3]), 0, HarnessGullyStrength());
    std::vector<FVoxelOctave> Gpu;
    SetGpuGlobals(P, Gpu);
    SetupCaves(P);
    PrintParams();
    const double Fine = P.Finest * 0.01;
    const auto Valleys = FindSites(P, 0, 6), Cliffs = FindSites(P, 1, 6), Uplands = FindSites(P, 2, 6);
    const std::string Out = Tag + "_cave2_";
    const int SiteIndex = (int)EnvD("SITE", 0);

    if (Mode == "info")
    {
        uint64_t Land = 0; double Cov = 0;
        const int Side = P.Side();
        for (int F = 0; F < 6; F++)
            for (int K = 0; K < P.N; K++)
                for (int J = 0; J < P.N; J++)
                {
                    const size_t I = (size_t)F * Side * Side + (size_t)(K + P.Pad) * Side + (J + P.Pad);
                    if (GCaveH[I] <= 0) continue;
                    Land++;
                    double D[3]; TexelDir(P, F, J, K, D);
                    Cov += MapAt(P, D).Coverage;
                }
        {
            std::vector<float> Rl;
            for (size_t i = 0; i < GCaveH.size(); i++) if (GCaveH[i] > 0 && GCaveP[i] > GKarstThreshold) Rl.push_back(GCaveR[i]);
            std::sort(Rl.begin(), Rl.end());
            if (!Rl.empty()) printf("karst relief: 10%% %.0f, 25%% %.0f, 50%% %.0f, 75%% %.0f, 90%% %.0f m\n", Rl[Rl.size() / 10], Rl[Rl.size() / 4], Rl[Rl.size() / 2], Rl[Rl.size() * 3 / 4], Rl[Rl.size() * 9 / 10]);
        }
        printf("land texels %llu, mean coverage %.3f (%.1f%% of the land's area covered)\n", (unsigned long long)Land, Cov / std::max<uint64_t>(Land, 1), 100.0 * Cov / std::max<uint64_t>(Land, 1));
        const char* Names[] = { "valley", "coast", "upland" };
        int k = 0;
        for (auto* Set : { &Valleys, &Cliffs, &Uplands })
        {
            for (auto& S : *Set)
            {
                const FVoxelCaveMap M = MapAt(P, S.Dir);
                const FColumn Col = ColumnAt(P, S.Dir, Fine);
                printf("  %-6s h %5.0f relief %5.0f flow %4.1f: map h %5.0f relief %5.0f coverage %.2f levels %.1f crawl %.2f canyon %.2f scale %.2f sea %.2f table %5.0f; land %6.0f\n",
                    Names[k], S.Height, S.Relief, S.Flow, M.Height, M.Relief, M.Coverage, M.Levels, M.Crawl, M.Canyon, M.Scale, M.SeaCliff, M.Table, Col.Land);
            }
            k++;
        }
    }
    else if (Mode == "map")
    {
        for (int s = 0; s < std::min<int>(2, (int)Valleys.size()); s++)
            MapImages(P, Out + "map_valley" + std::to_string(s), Valleys[s].Dir, EnvD("MAP_WIDTH", 120e3), 600);
        if (!Cliffs.empty()) MapImages(P, Out + "map_coast0", Cliffs[0].Dir, EnvD("MAP_WIDTH", 120e3), 600);
    }
    else if (Mode == "views")
    {
        const std::string Want = getenv("VIEWS") ? getenv("VIEWS") : "sec,plan,surface,pass,cavern,entrance,sea";
        auto Has = [&](const char* V) { return Want.find(V) != std::string::npos; };
        FSite V0 = Valleys[std::min<int>(SiteIndex, (int)Valleys.size() - 1)];
        SystemCentre(P, V0.Dir, 5000, V0.Dir);
        if (Has("sec"))
        {
            double E1[3], E2[3]; Frame(V0.Dir, E1, E2);
            const FVoxelCaveMap M = MapAt(P, V0.Dir);
            const double ZLo = M.Table - 80, ZHi = std::max(M.Height + 150.0, M.Table + 250.0);
            Section(P, Out + "sec_wide.ppm", V0.Dir, E1, 6000, ZLo, ZHi, 1200, 400, Fine);
            Section(P, Out + "sec_near.ppm", V0.Dir, E2, 1500, M.Table - 40, M.Table + 160, 1200, 320, Fine);
        }
        const double PlanW = EnvD("PLAN_WIDTH", 4000);
        FGrid G;
        if (Has("plan") || Has("surface")) G = MakeGrid(P, V0.Dir, PlanW, (int)EnvD("PLAN_PX", 700), Fine);
        if (Has("plan"))
            for (int L = 0; L < (int)VoxelShader::CaveLevelsMax; L++)
                Plan(P, Out + "plan_level" + std::to_string(L) + ".ppm", G, Fine, 1.5, L);
        if (Has("surface")) Plan(P, Out + "plan_all.ppm", G, Fine, 2.0, -1);
        // Passages of each section, from inside (a headlight).
        if (Has("pass"))
        {
            const uint Kinds[3] = { VOXEL_CAVE_KIND_TUBE, VOXEL_CAVE_KIND_CRAWL, VOXEL_CAVE_KIND_CANYON };
            const char* Names[3] = { "tube", "crawl", "canyon" };
            for (int k = 0; k < 3; k++)
            {
                double D[3], Z;
                bool bFound = false;
                for (size_t s = 0; s < Valleys.size() && !bFound; s++) bFound = FindInside(P, Valleys[s].Dir, 3000, 1.2, D, &Z, Kinds[k], 7 + k);
                for (size_t s = 0; s < Uplands.size() && !bFound; s++) bFound = FindInside(P, Uplands[s].Dir, 3000, 1.2, D, &Z, Kinds[k], 7 + k);
                if (!bFound) { printf("  no %s found\n", Names[k]); continue; }
                // Look along the passage: the direction of least density change (probe 16 headings).
                const FGrid GL = MakeGrid(P, D, 400, 200, Fine);
                double E1[3], E2[3]; Frame(D, E1, E2);
                double Eye[3]; Point(P, D, Z, Eye);
                double Best = -1e9, Fwd[3] = { E1[0], E1[1], E1[2] };
                for (int h = 0; h < 16; h++)
                {
                    const double An = h * M_PI / 8;
                    double F3[3]; for (int a = 0; a < 3; a++) F3[a] = E1[a] * std::cos(An) + E2[a] * std::sin(An);
                    double Open = 0;
                    for (double T = 2; T < 40; T += 2) { double X[3]; for (int a = 0; a < 3; a++) X[a] = Eye[a] + F3[a] * T; Open += std::min(DensityGrid(P, GL, X, Fine).D, 3.0f); }
                    if (Open > Best) { Best = Open; for (int a = 0; a < 3; a++) Fwd[a] = F3[a]; }
                }
                March(P, Out + "march_" + Names[k] + ".ppm", GL, Eye, Fwd, 80, 640, 400, Fine, 150, true);
            }
        }
        // Caverns of each tier: from inside near one end, looking across its long axis.
        if (Has("cavern"))
        {
            std::vector<FFoundCavern> Found;
            for (auto& S : Valleys) FindCellSites(P, S.Dir, 12000, &Found, nullptr);
            for (uint Tier = 0; Tier < 3; Tier++)
            {
                const FFoundCavern* Pick = nullptr;
                int Buried = 0, OfTier = 0;
                for (auto& F : Found)
                {
                    if (F.Tier != Tier) continue;
                    OfTier++;
                    double DC[3]; PosDir(P, F.Face, F.Site.C, DC);
                    if (ColumnAt(P, DC, Fine).Land < F.Site.Floor + F.Site.RZ * 1.8 + VoxelShader::CaveCoverM) continue;
                    Buried++;
                    if (!Pick || F.Site.RX > Pick->Site.RX) Pick = &F;
                }
                printf("  tier %u: %d sites, %d under the real land\n", Tier, OfTier, Buried);
                if (!Pick) { printf("  no buried cavern of tier %u found\n", Tier); continue; }
                double D[3]; PosDir(P, Pick->Face, Pick->Site.C, D);
                const double Span = Pick->Site.RX * 1.6;
                const FGrid GL = MakeGrid(P, D, std::max(Span * 3.0, 200.0), 260, Fine);
                // The cavern's long axis, as the field takes it: u's direction turned by the yaw.
                double AX[3];
                CavernAxis(P, Pick->Face, Pick->Site.C, Pick->Site.Yaw, AX);
                double Cam[3]; for (int a = 0; a < 3; a++) Cam[a] = D[a] - AX[a] * (Pick->Site.RX * 0.75) / SeaM(P); Normalize(Cam);
                const double Z = Pick->Site.Floor + Pick->Site.RZ * 0.6;
                double Eye[3]; Point(P, Cam, Z, Eye);
                const double Ax[3] = { AX[0], AX[1], AX[2] };
                {
                    const FColumn CC = ColumnAt(P, Cam, Fine);
                    const FDensity Dc = DensityAt(P, CC, Z, Fine);
                    printf("  cavern tier %u: r %.0f x %.0f, %.0f tall, floor %.0f m (bake %.0f, land %.0f m); the camera's density %.1f (kind %u)\n", Tier, Pick->Site.RX, Pick->Site.RY, Pick->Site.RZ * 1.55, Pick->Site.Floor, Pick->Site.Height, CC.Land, Dc.D, Dc.Kind);
                }
                March(P, Out + "march_cavern" + std::to_string(Tier) + ".ppm", GL, Eye, Ax, 85, 640, 400, Fine, Span * 3, true);
            }
        }
        // Entrances: a ramp and a sinkhole from outside (the sun), and the sinkhole from below.
        if (Has("entrance"))
        {
            std::vector<FFoundEntrance> Found;
            for (auto& S : Valleys) FindCellSites(P, S.Dir, 12000, nullptr, &Found);
            for (auto& S : Uplands) FindCellSites(P, S.Dir, 12000, nullptr, &Found);
            for (uint Ramp = 0; Ramp < 2; Ramp++)
            {
                // Candidates nearest the wanted rock first; the first that opens in the real land
                // (the map's height can stand well above a valley the site sits in).
                std::vector<const FFoundEntrance*> Cands;
                for (auto& F : Found) if (F.Site.Ramp == Ramp) Cands.push_back(&F);
                const double WantRock = Ramp ? 40.0 : 120.0;
                std::sort(Cands.begin(), Cands.end(), [&](const FFoundEntrance* A, const FFoundEntrance* B) { return std::fabs(A->Site.Rock - WantRock) < std::fabs(B->Site.Rock - WantRock); });
                const FFoundEntrance* Pick = nullptr;
                double D[3] = { 0, 0, 1 }, Mouth[3] = { 0, 0, 1 };
                for (size_t c = 0; c < Cands.size() && c < 40 && !Pick; c++)
                {
                    PosDir(P, Cands[c]->Face, Cands[c]->Site.C, D);
                    if (ColumnAt(P, D, Fine).Land < Cands[c]->Site.Bottom + 20.0) continue;
                    // Where it opens: the nearest surface column whose point 0.7 m down is this kind.
                    const uint Want = Ramp ? VOXEL_CAVE_KIND_RAMP : VOXEL_CAVE_KIND_SINKHOLE;
                    const double W = Ramp ? 1400.0 : 200.0; const int Px = Ramp ? 350 : 100;
                    const FGrid GS = MakeGrid(P, D, W, Px, Fine);
                    double BestR = 1e18;
                    for (int y = 0; y < Px; y++) for (int x = 0; x < Px; x++)
                    {
                        const FColumn& Col = GS.At(x, y);
                        const FDensity Dn = DensityAt(P, Col, Col.Land - 0.7, Fine);
                        if (Dn.D <= 0 || Dn.Kind != Want) continue;
                        const double R2 = (x - Px / 2.0) * (x - Px / 2.0) + (y - Px / 2.0) * (y - Px / 2.0);
                        if (R2 < BestR) { BestR = R2; for (int a = 0; a < 3; a++) Mouth[a] = Col.Dir[a]; }
                    }
                    if (BestR < 1e17) Pick = Cands[c];
                }
                if (!Pick) { printf("  no %s found that opens\n", Ramp ? "ramp" : "sinkhole"); continue; }
                double E1[3], E2[3]; Frame(D, E1, E2);
                const FGrid GL = MakeGrid(P, Mouth, 500, 260, Fine);
                // From outside: 70 m off on the downhill side, 20 m above the land, looking at it.
                double Best = 1e9, CamD[3] = { Mouth[0], Mouth[1], Mouth[2] };
                for (int h = 0; h < 16; h++)
                {
                    double CD[3]; DirAt(P, Mouth, E1, E2, std::cos(h * M_PI / 8) * 70, std::sin(h * M_PI / 8) * 70, CD);
                    const double L = GridColumn(P, GL, CD).Land;
                    if (L < Best) { Best = L; for (int a = 0; a < 3; a++) CamD[a] = CD[a]; }
                }
                const FColumn CC = ColumnAt(P, CamD, Fine), C0 = ColumnAt(P, Mouth, Fine);
                double Eye[3]; Point(P, CamD, CC.Land + 20, Eye);
                double Tgt[3]; Point(P, Mouth, C0.Land - 4, Tgt);
                double Fwd[3]; for (int a = 0; a < 3; a++) Fwd[a] = Tgt[a] - Eye[a];
                printf("  %s: %.0f m of rock over its passage by the bake (bake %.0f, land at the site %.0f m, the mouth at %.0f m)\n", Ramp ? "ramp" : "sinkhole", Pick->Site.Rock, Pick->Site.Height, ColumnAt(P, D, Fine).Land, C0.Land);
                March(P, Out + "march_" + (Ramp ? "ramp" : "sinkhole") + ".ppm", GL, Eye, Fwd, 70, 640, 400, Fine, 2000, false);
                Section(P, Out + "sec_" + (Ramp ? "ramp" : "sinkhole") + ".ppm", D, E1, 400, Pick->Site.Bottom - 30, C0.Land + 40, 800, 320, Fine);
            }
            // A valley mouth, if the surface plan finds an opening that isn't an entrance.
        }
        if (Has("sea") && !Cliffs.empty())
        {
            // Find a sea cave: scan the cliff sites' coast at sea level.
            bool bDone = false;
            for (size_t s = 0; s < Cliffs.size() && !bDone; s++)
            {
                double D[3], Z;
                std::mt19937 Rng(5); std::uniform_real_distribution<double> U(-1, 1);
                double E1[3], E2[3]; Frame(Cliffs[s].Dir, E1, E2);
                for (int i = 0; i < 40000 && !bDone; i++)
                {
                    DirAt(P, Cliffs[s].Dir, E1, E2, U(Rng) * 4000, U(Rng) * 4000, D);
                    const FColumn Col = ColumnAt(P, D, Fine);
                    if (Col.Land < 15) continue;
                    Z = 2.0;
                    const FDensity Ds = DensityAt(P, Col, Z, Fine);
                    if (Ds.Kind != VOXEL_CAVE_KIND_SEA || Ds.Cave > -1.0f) continue;
                    // A cliff: the sea within 50 m of a point 20 m up or more.
                    if (Col.Land < 20.0) continue;
                    bool bSea = false;
                    for (int h = 0; h < 16 && !bSea; h++) { double CD[3]; DirAt(P, D, E1, E2, std::cos(h * M_PI / 8) * 50, std::sin(h * M_PI / 8) * 50, CD); bSea = ColumnAt(P, CD, Fine).Land < -1.0; }
                    if (!bSea) continue;
                    // A camera out at sea: 140 m from the point down the land's slope, looking back.
                    const FGrid GL = MakeGrid(P, D, 700, 280, Fine);
                    double Best = 1e9, Cam[3] = { 0, 0, 0 };
                    for (int h = 0; h < 16; h++)
                    {
                        double CD[3]; DirAt(P, D, E1, E2, std::cos(h * M_PI / 8) * 140, std::sin(h * M_PI / 8) * 140, CD);
                        const double L = GridColumn(P, GL, CD).Land;
                        if (L < Best) { Best = L; for (int a = 0; a < 3; a++) Cam[a] = CD[a]; }
                    }
                    double Eye[3]; Point(P, Cam, 6.0, Eye);
                    double Tgt[3]; Point(P, D, 3.0, Tgt);
                    double Fwd[3]; for (int a = 0; a < 3; a++) Fwd[a] = Tgt[a] - Eye[a];
                    March(P, Out + "march_sea.ppm", GL, Eye, Fwd, 70, 640, 400, Fine, 1500, false);
                    double Tn[3]; Tangent(D, Cam, Tn);
                    double Ax[3] = { Tn[0], Tn[1], Tn[2] };
                    Section(P, Out + "sec_sea.ppm", D, Ax, 600, -15, 60, 900, 240, Fine);
                    bDone = true;
                }
            }
            if (!bDone) printf("  no sea cave found\n");
        }
    }
    else if (Mode == "sites")
    {
        // Caverns and entrances over 12 km around each valley and upland site, per 1,000 km^2 of
        // covered land (coverage > 0.3).
        using namespace VoxelShader;
        double Km2 = 0; int Count[3] = {}, Ramps = 0, Sinks = 0;
        double RSum[3] = {}, RMax[3] = {}, Rock[2] = {};
        for (auto* Set : { &Valleys, &Uplands })
            for (auto& S : *Set)
            {
                std::vector<FFoundCavern> Cv; std::vector<FFoundEntrance> En;
                FindCellSites(P, S.Dir, 12000, &Cv, &En);
                double E1[3], E2[3]; Frame(S.Dir, E1, E2);
                int Cov = 0;
                for (int y = 0; y < 120; y++) for (int x = 0; x < 120; x++)
                {
                    double D[3]; DirAt(P, S.Dir, E1, E2, (x + 0.5) * 200 - 12000, (y + 0.5) * 200 - 12000, D);
                    if (MapAt(P, D).Coverage > 0.3f) Cov++;
                }
                Km2 += Cov * 0.04;
                for (auto& C : Cv) { Count[C.Tier]++; RSum[C.Tier] += C.Site.RX; RMax[C.Tier] = std::max(RMax[C.Tier], (double)C.Site.RX); }
                for (auto& E : En) { if (E.Site.Ramp) { Ramps++; Rock[0] += E.Site.Rock; } else { Sinks++; Rock[1] += E.Site.Rock; } }
            }
        // The search squares (24 km) hold more than their circles; the counts are per square.
        printf("sites over %.0f km^2 of covered land:\n", Km2);
        const char* T[3] = { "small", "medium", "large" };
        for (int t = 0; t < 3; t++)
            printf("  caverns %-6s %5d: %7.1f per 1,000 km^2, mean r %.0f m, max %.0f m\n", T[t], Count[t], Count[t] / std::max(Km2, 1e-9) * 1000, RSum[t] / std::max(Count[t], 1), RMax[t]);
        printf("  entrances: %d ramps (mean rock %.0f m), %d sinkholes (mean rock %.0f m): %.1f per 1,000 km^2\n", Ramps, Rock[0] / std::max(Ramps, 1), Sinks, Rock[1] / std::max(Sinks, 1), (Ramps + Sinks) / std::max(Km2, 1e-9) * 1000);
    }
    else if (Mode == "mouths")
    {
        double Km2 = 0; int Comp = 0; std::map<uint, int> ByKind;
        for (int s = 0; s < std::min<int>(3, (int)Valleys.size()); s++)
        {
            double C[3]; SystemCentre(P, Valleys[s].Dir, 5000, C);
            // MOUTH_FOOT: the footprint (m) the openings are counted at (a coarser brick level).
            const double Foot = EnvD("MOUTH_FOOT", Fine);
            const FGrid G = MakeGrid(P, C, EnvD("MOUTH_WIDTH", 5000), (int)EnvD("MOUTH_PX", 1250), Foot);
            const FMouthStats M = CountMouths(P, G, Foot);
            Km2 += M.CoveredKm2; Comp += M.Components;
            for (auto& [K, N] : M.ByKind) ByKind[K] += N;
            printf("  valley %d: %.1f km^2 covered of %.1f, %d openings (%d texels)\n", s, M.CoveredKm2, M.AreaKm2, M.Components, M.OpenTexels);
        }
        printf("openings: %d over %.1f km^2 covered: %.0f per 1,000 km^2; by kind:", Comp, Km2, Comp / std::max(Km2, 1e-9) * 1000);
        for (auto& [K, N] : ByKind) printf(" %u:%d", K, N);
        printf("\n");
    }
    else if (Mode == "reach")
    {
        // The share of cave volume reachable from the surface, around a cave system's centre:
        // a lazy 6-neighbour flood at REACH_VOXEL (m) through cave air, seeded where cave air
        // meets the land surface anywhere in the REACH_WIDTH window; the cave volume by columns
        // scanned at random in the window's inner half (each cave voxel a sample, so the share is
        // by volume), each tested against the flooded set.
        const double W = EnvD("REACH_WIDTH", 4000), V = EnvD("REACH_VOXEL", 1.0);
        const int Samples = (int)EnvD("REACH_COLUMNS", 30000);
        for (int s = 0; s < std::min<int>((int)EnvD("REACH_SITES", 3), (int)Valleys.size()); s++)
        {
            double C[3]; SystemCentre(P, Valleys[s].Dir, 5000, C);
            const FGrid G = MakeGrid(P, C, W, (int)std::lround(W / 4.0), Fine);
            const int NX = (int)std::lround(W / V);
            double ZLo = 1e9;
            for (const FColumn& Cl : G.Cols) { const FVoxelCaveMap M = MapAt(P, Cl.Dir); ZLo = std::min(ZLo, M.Table - VoxelShader::VoxelCaveOffsetMax() - 30.0); }
            ZLo = std::max(ZLo, VoxelShader::CaveFloorClearM - 5.0);
            auto Col = [&](int x, int y) { double D[3]; DirAt(P, G.C, G.E1, G.E2, (x + 0.5) * V - 0.5 * W, (y + 0.5) * V - 0.5 * W, D); return GridColumn(P, G, D); };
            auto ZOf = [&](int z) { return ZLo + (z + 0.5) * V; };
            auto Key = [&](int x, int y, int z) { return ((int64_t)z * NX + y) * NX + x; };
            auto IsCave = [&](const FColumn& Cl, int z) { const double Zm = ZOf(z); if (Zm >= Cl.Land || Cl.Land - Zm > 400.0) return false; return DensityAt(P, Cl, Zm, Fine).D > 0; };
            // Seeds: the top voxel under the land, cave air.
            std::vector<std::vector<int64_t>> Rows(NX);
            ParallelFor(NX, [&](int y) {
                for (int x = 0; x < NX; x++)
                {
                    const FColumn Cl = Col(x, y);
                    const int z = (int)std::floor((Cl.Land - ZLo) / V - 0.5);
                    if (z >= 0 && IsCave(Cl, z)) Rows[y].push_back(Key(x, y, z));
                }
            });
            std::unordered_set<int64_t> Seen;
            std::vector<int64_t> Stack;
            for (auto& R : Rows) for (int64_t k : R) if (Seen.insert(k).second) Stack.push_back(k);
            const size_t Seeds = Stack.size();
            const int Nb[6][3] = { {1,0,0},{-1,0,0},{0,1,0},{0,-1,0},{0,0,1},{0,0,-1} };
            while (!Stack.empty())
            {
                const int64_t i = Stack.back(); Stack.pop_back();
                const int x = (int)(i % NX), y = (int)((i / NX) % NX), z = (int)(i / ((int64_t)NX * NX));
                for (auto& d : Nb)
                {
                    const int X = x + d[0], Y = y + d[1], Z = z + d[2];
                    if (X < 0 || Y < 0 || Z < 0 || X >= NX || Y >= NX) continue;
                    const int64_t n = Key(X, Y, Z);
                    if (Seen.count(n)) continue;
                    if (IsCave(Col(X, Y), Z)) { Seen.insert(n); Stack.push_back(n); }
                }
            }
            // The volume: random columns in the inner half, every cave voxel in them.
            std::atomic<int64_t> Cave{ 0 }, Reached{ 0 };
            ParallelFor(Samples, [&](int k) {
                std::mt19937 R((uint32_t)(k * 7919 + s * 104729 + 1)); const uint32_t H1 = R(), H2 = R();
                const int x = NX / 4 + (int)(H1 % (uint32_t)(NX / 2)), y = NX / 4 + (int)(H2 % (uint32_t)(NX / 2));
                const FColumn Cl = Col(x, y);
                const int ZTop = (int)std::floor((Cl.Land - ZLo) / V);
                int64_t Cv = 0, Rc = 0;
                for (int z = std::max(0, ZTop - (int)(400.0 / V)); z <= ZTop; z++)
                    if (IsCave(Cl, z)) { Cv++; if (Seen.count(Key(x, y, z))) Rc++; }
                Cave += Cv; Reached += Rc;
            });
            if (getenv("REACH_DEBUG"))
                for (int k = 0; k < 12; k++)
                {
                    const int x = NX / 2 + (k - 6) * NX / 16, y = NX / 2;
                    const FColumn Cl = Col(x, y);
                    const FVoxelCaveMap M = MapAt(P, Cl.Dir);
                    double Best = -1e9, BestZ = 0; int Stage = 0;
                    for (double Z = Cl.Land - 1; Z > Cl.Land - 400; Z -= 0.5) { const FDensity Dn = DensityAt(P, Cl, Z, Fine); Stage = std::max(Stage, (int)Dn.Stage); if (Dn.D > Best) { Best = Dn.D; BestZ = Z; } }
                    printf("    col %d: land %.0f table %.0f cov %.2f sys %.2f: max D %.2f at %.0f, stage %d\n", x, Cl.Land, M.Table, M.Coverage, VoxelShader::VoxelCaveSystemAt(PosOf(P, Cl.Dir)), Best, BestZ, Stage);
                }
            const double ColM2 = (W * 0.5) * (W * 0.5) / Samples;
            printf("  valley %d: %.1f km window, %.1f m voxels: %zu seeds, %zu voxels flooded (%.0f m^3); cave in the inner half ~%.0f m^3 (%lld samples), reachable %.1f%%\n",
                s, W / 1000, V, Seeds, Seen.size(), Seen.size() * V * V * V, (double)Cave.load() * V * ColM2, (long long)Cave.load(), 100.0 * Reached.load() / std::max<int64_t>(Cave.load(), 1));
        }
    }
    else if (Mode == "engine")
    {
        // K2b: the engine's entry points on the harness's planet. (1) The sample from a
        // double-float position (VoxelCaveSampleDF, the CPU density's and the GPU's) against the
        // harness's (SampleAt): cells, fractions, frame, and the distance. (2) The solid-region test
        // (VoxelCaveBoxMayHold) against a 9^3 grid in each box: a miss is a box holding a cave
        // (some grid point within a footprint of a wall or inside) that the test calls empty.
        using namespace VoxelShader;
        std::mt19937 Rng(23);
        std::uniform_real_distribution<double> U(-1, 1), U01(0, 1);
        double MaxCell = 0, MaxFrame = 0, MaxDist = 0; int NSamp = 0, NNear = 0;
        int Boxes = 0, Held = 0, Culled = 0, Miss = 0, Truth = 0;
        for (int s = 0; s < std::min<int>(3, (int)Valleys.size()); s++)
        {
            double C[3]; SystemCentre(P, Valleys[s].Dir, 5000, C);
            double E1[3], E2[3]; Frame(C, E1, E2);
            for (int i = 0; i < 4000; i++)
            {
                double D[3]; DirAt(P, C, E1, E2, U(Rng) * 1500, U(Rng) * 1500, D);
                const FColumn Col = ColumnAt(P, D, Fine);
                const FVoxelCaveMap M = MapAt(P, D);
                const double Z = M.Table + U01(Rng) * (Col.Land - M.Table + 20.0) - 20.0;
                const FVoxelCaveSample S1 = SampleAt(P, Col, Z, Fine);
                const double R = SeaM(P) + Z;
                const FVoxelCaveSample S2 = VoxelCaveSampleDF(DF(D[0] * R * 100.0), DF(D[1] * R * 100.0), DF(D[2] * R * 100.0), DF(R * 100.0), DF(P.SeaRadius),
                    S1.Land, S1.Bake, S1.Footprint);
                if (S2.Face != S1.Face) continue;
                MaxCell = std::max({ MaxCell, std::fabs((S2.IU - S1.IU) + (double)(S2.FU - S1.FU)), std::fabs((S2.IV - S1.IV) + (double)(S2.FV - S1.FV)) });
                MaxFrame = std::max({ MaxFrame, (double)length(S2.EU - S1.EU) / (double)length(S1.EU), (double)length(S2.EV - S1.EV) / (double)length(S1.EV) });
                const float D1 = VoxelCaveDistance(S1).Distance, D2 = VoxelCaveDistance(S2).Distance;
                NSamp++;
                if (D1 < 20.0f || D2 < 20.0f) { NNear++; MaxDist = std::max(MaxDist, (double)std::fabs(D1 - D2)); }
            }
            // Boxes: 16 footprints a side (a brick), footprints 1..32 m, centres from 600 m under
            // the land to the land.
            for (int i = 0; i < 700; i++)
            {
                const double Foot = Fine * std::pow(2.0, (double)(i % 6));
                const double Half = 8.0 * Foot;
                double D[3]; DirAt(P, C, E1, E2, U(Rng) * 1500, U(Rng) * 1500, D);
                const FColumn Col = ColumnAt(P, D, Fine);
                const double Z = Col.Land - U01(Rng) * 600.0;
                const double R = SeaM(P) + Z;
                double Ctr[3]; for (int a = 0; a < 3; a++) Ctr[a] = D[a] * R;
                const bool bHold = VoxelCaveBoxMayHold(DF((Ctr[0] - Half) * 100.0), DF((Ctr[1] - Half) * 100.0), DF((Ctr[2] - Half) * 100.0),
                    DF((Ctr[0] + Half) * 100.0), DF((Ctr[1] + Half) * 100.0), DF((Ctr[2] + Half) * 100.0), DF(P.SeaRadius), (float)Foot);
                bool bTruth = false;
                for (int g = 0; g < 729 && !bTruth; g++)
                {
                    double X[3] = { Ctr[0] + Half * ((g % 9) / 4.0 - 1.0), Ctr[1] + Half * (((g / 9) % 9) / 4.0 - 1.0), Ctr[2] + Half * ((g / 81) / 4.0 - 1.0) };
                    const double RX = std::sqrt(X[0] * X[0] + X[1] * X[1] + X[2] * X[2]);
                    double DX[3] = { X[0] / RX, X[1] / RX, X[2] / RX };
                    const FColumn CX = ColumnAt(P, DX, Foot);
                    const FDensity Dn = DensityAt(P, CX, RX - SeaM(P), Foot);
                    if (RX - SeaM(P) < CX.Land && Dn.Cave < (float)Foot) bTruth = true;
                }
                Boxes++; Held += bHold; Truth += bTruth; Culled += !bHold; Miss += bTruth && !bHold;
            }
        }
        printf("sample from a double-float position against the harness's: %d samples, cells+fraction within %.2e, frame within %.2e; distance within %.3f m (%d near caves)\n",
            NSamp, MaxCell, MaxFrame, MaxDist, NNear);
        printf("solid-region test: %d boxes (16 footprints a side, 1..32 m), %d hold a cave by the grid, the test keeps %d and calls %d empty: %d misses\n",
            Boxes, Truth, Held, Culled, Miss);
    }
    else if (Mode == "slope")
    {
        // Points near walls (|cave| < 6 m) around the sites; central differences at 5 cm.
        std::mt19937 Rng(11);
        std::uniform_real_distribution<double> U(-1, 1);
        const int Want = (int)EnvD("SLOPE_N", 4000);
        std::vector<std::array<double, 4>> Pts;
        for (auto* Set : { &Valleys, &Uplands, &Cliffs })
            for (const auto& Site : *Set)
            {
                double E1[3], E2[3]; Frame(Site.Dir, E1, E2);
                int Got = 0;
                double C0[3]; SystemCentre(P, Site.Dir, 5000, C0);
                for (int t = 0; t < 400000 && Got < Want / 18; t++)
                {
                    double D[3]; DirAt(P, C0, E1, E2, U(Rng) * 2500, U(Rng) * 2500, D);
                    const FVoxelCaveMap M = MapAt(P, D);
                    const double Z = Set == &Cliffs ? -1.0 + 14.0 * (0.5 + 0.5 * U(Rng)) : M.Table - 30 + (0.5 + 0.5 * U(Rng)) * (VoxelShader::CaveLevelM * M.Levels + 80);
                    FColumn C; for (int a = 0; a < 3; a++) C.Dir[a] = D[a];
                    C.Bake = M.Height; C.Land = Set == &Cliffs ? 40.0 : M.Height + 400;
                    const FVoxelCaveResult R = VoxelShader::VoxelCaveDistance(SampleAt(P, C, Z, Fine));
                    if (std::fabs(R.Distance) < 30) { Pts.push_back({ D[0], D[1], D[2], Z }); Got++; }
                }
            }
        // Around cavern and entrance sites (their shapes), inside the systems near the valleys.
        for (const auto& Site : Valleys)
        {
            double C[3]; SystemCentre(P, Site.Dir, 5000, C);
            std::vector<FFoundCavern> Cv; std::vector<FFoundEntrance> En;
            FindCellSites(P, C, 8000, &Cv, &En);
            for (size_t k = 0; k < Cv.size() && k < 40; k++)
            {
                double D0[3]; PosDir(P, Cv[k].Face, Cv[k].Site.C, D0);
                double E1[3], E2[3]; Frame(D0, E1, E2);
                const double R = Cv[k].Site.RX * 1.3;
                for (int t = 0; t < 40; t++)
                {
                    double D[3]; DirAt(P, D0, E1, E2, U(Rng) * R, U(Rng) * R, D);
                    Pts.push_back({ D[0], D[1], D[2], Cv[k].Site.Floor + (0.5 + 0.5 * U(Rng)) * Cv[k].Site.RZ * 1.8 });
                }
            }
            for (size_t k = 0; k < En.size() && k < 40; k++)
            {
                double D0[3]; PosDir(P, En[k].Face, En[k].Site.C, D0);
                double E1[3], E2[3]; Frame(D0, E1, E2);
                const double R = En[k].Site.Ramp ? 120.0 : En[k].Site.RTop * 1.3;
                for (int t = 0; t < 40; t++)
                {
                    double D[3]; DirAt(P, D0, E1, E2, U(Rng) * R, U(Rng) * R, D);
                    Pts.push_back({ D[0], D[1], D[2], En[k].Site.Bottom + (0.5 + 0.5 * U(Rng)) * (En[k].Site.Rock + 20.0) });
                }
            }
        }
        std::vector<double> GC, GD, GCr;
        std::map<uint, std::vector<double>> ByKind;
        std::mutex Mx;
        auto Measure = [&](std::vector<double>& Into, bool bDensity, bool bKinds) {
            ParallelFor((int)Pts.size(), [&](int i) {
                const double* D = Pts[i].data(); const double Z = Pts[i][3];
                double X[3]; Point(P, D, Z, X);
                auto Eval = [&](const double Y[3]) { const double R = std::sqrt(Y[0] * Y[0] + Y[1] * Y[1] + Y[2] * Y[2]); double Dd[3] = { Y[0] / R, Y[1] / R, Y[2] / R };
                    return DensityAt(P, ColumnAt(P, Dd, Fine), R - SeaM(P), Fine); };
                const FDensity C0 = Eval(X);
                if (std::fabs(C0.Cave) > 6) return;
                const double H = 0.05;
                double G[3];
                for (int a = 0; a < 3; a++)
                {
                    double A1[3] = { X[0], X[1], X[2] }, A2[3] = { X[0], X[1], X[2] }; A1[a] += H; A2[a] -= H;
                    const FDensity F1 = Eval(A1), F2 = Eval(A2);
                    if (!bDensity && std::max(F1.Cave, F2.Cave) > 1e8f) return;
                    G[a] = bDensity ? (F1.D - F2.D) / (2 * H) : (F1.Cave - F2.Cave) / (2 * H);
                }
                const double g = std::sqrt(G[0] * G[0] + G[1] * G[1] + G[2] * G[2]);
                std::lock_guard<std::mutex> Lk(Mx); Into.push_back(g);
                if (bKinds) ByKind[C0.Kind].push_back(g);
            });
        };
        Measure(GC, false, true);
        Measure(GD, true, false);
        const float Rough = VoxelShader::CaveRoughShare, Bed = VoxelShader::CaveBeddingM;
        VoxelShader::CaveRoughShare = 0; VoxelShader::CaveBeddingM = 0;
        Measure(GCr, false, false);
        VoxelShader::CaveRoughShare = Rough; VoxelShader::CaveBeddingM = Bed;
        auto Report = [](const std::string& What, std::vector<double>& V) {
            if (V.empty()) { printf("  %s: none\n", What.c_str()); return; }
            std::sort(V.begin(), V.end());
            auto Q = [&](double q) { return V[std::min(V.size() - 1, (size_t)(q * V.size()))]; };
            printf("  %-48s %5zu points: median %.3f, 99%% %.3f, 99.9%% %.3f, max %.3f\n", What.c_str(), V.size(), Q(0.5), Q(0.99), Q(0.999), V.back());
        };
        printf("slope near walls (|cave| < 6 m):\n");
        Report("|grad cave distance|, detail off", GCr);
        Report("|grad cave distance|", GC);
        Report("|grad carved density|", GD);
        for (auto& [K, V] : ByKind) Report("  kind " + std::to_string(K), V);
    }
    else if (Mode == "cost")
    {
        // One sample at a time around the valley sites: the land chain; the cave term above the
        // land, deep below, and in its band.
        std::mt19937 Rng(9); std::uniform_real_distribution<double> U(-1, 1);
        struct FCase { const char* Name; int Which; };
        const FCase Cases[] = { { "5 m above the land", 0 }, { "1.5 km below the land", 1 }, { "in the band (levels)", 2 }, { "near walls", 3 } };
        for (const FCase& Cs : Cases)
        {
            std::vector<std::pair<FColumn, double>> Pts;
            for (auto& S : Valleys)
            {
                double E1[3], E2[3]; Frame(S.Dir, E1, E2);
                int Got = 0;
                for (int t = 0; t < 20000 && Got < 600; t++)
                {
                    double D[3]; DirAt(P, S.Dir, E1, E2, U(Rng) * 3000, U(Rng) * 3000, D);
                    const FColumn Col = ColumnAt(P, D, Fine);
                    const FVoxelCaveMap M = MapAt(P, D);
                    double Z = Cs.Which == 0 ? Col.Land + 5 : (Cs.Which == 1 ? Col.Land - 1500 : M.Table - 20 + (0.5 + 0.5 * U(Rng)) * (VoxelShader::CaveLevelM * M.Levels + 40));
                    if (Cs.Which >= 2 && (Col.Land - Z < 20 || M.Coverage < 0.3f)) continue;
                    if (Cs.Which == 3) { const FDensity Dd = DensityAt(P, Col, Z, Fine); if (std::fabs(Dd.Cave) > 4) continue; }
                    Pts.push_back({ Col, Z }); Got++;
                }
            }
            GCount = FCaveCounters();
            const int Rep = 3;
            double Sink = 0;
            double T0 = Now();
            for (int r = 0; r < Rep; r++) for (auto& [C, Z] : Pts) Sink += Terms(P, C.Dir, Fine * 100.0).Height;
            const double TL = (Now() - T0) / (Rep * Pts.size());
            T0 = Now();
            for (int r = 0; r < Rep; r++) for (auto& [C, Z] : Pts) Sink += VoxelShader::VoxelCaveDistance(SampleAt(P, C, Z, Fine)).Distance;
            const double TC = (Now() - T0) / (Rep * Pts.size());
            const double N = (double)Rep * Pts.size();
            printf("  %-22s %4zu points: land chain %.2f us, cave term %.3f us (%.1f%%); levels %.2f, near %.2f, sites %.2f, detail %.2f a sample [%g]\n",
                Cs.Name, Pts.size(), TL * 1e6, TC * 1e6, 100 * TC / TL, GCount.Levels / N, GCount.Near / N, GCount.Sites / N, GCount.Detail / N, Sink * 1e-30);
            // The sites' share: the same samples with the caverns and entrances off.
            {
                const float S0 = VoxelShader::CaveCavernShare0, S1 = VoxelShader::CaveCavernShare1, S2 = VoxelShader::CaveCavernShare2, SE = VoxelShader::CaveEntranceShare;
                VoxelShader::CaveCavernShare0 = VoxelShader::CaveCavernShare1 = VoxelShader::CaveCavernShare2 = 0.0f;
                const uint EC = VoxelShader::CaveEntranceCells; VoxelShader::CaveEntranceCells = 1u << 20;
                double T1 = Now();
                for (int r = 0; r < Rep; r++) for (auto& [C, Z] : Pts) Sink += VoxelShader::VoxelCaveDistance(SampleAt(P, C, Z, Fine)).Distance;
                const double TN = (Now() - T1) / (Rep * Pts.size());
                VoxelShader::CaveCavernShare0 = S0; VoxelShader::CaveCavernShare1 = S1; VoxelShader::CaveCavernShare2 = S2; VoxelShader::CaveEntranceShare = SE; VoxelShader::CaveEntranceCells = EC;
                printf("  %-22s without caverns and entrances: %.3f us\n", "", TN * 1e6);
            }
        }
    }
    else if (Mode == "bricks")
    {
        const double Slope = EnvD("BRICK_SLOPE", 3.5), Factor = EnvD("BRICK_FACTOR", 2.5);
        const int Top = (int)EnvD("BRICK_TOP", 7), CPB = (int)EnvD("BRICK_CELLS", 16);
        const double Box = EnvD("BRICK_BOX", 3000);
        auto Run = [&](const char* Name, const double Cam[3]) {
            const FBrickCount A = Bricks(P, Cam, Top, Box, CPB, Factor, Slope, false);
            const FBrickCount B = Bricks(P, Cam, Top, Box, CPB, Factor, Slope, true);
            int WA = 0, WB = 0, SA = 0, SB = 0;
            printf("  %s:\n   level  wanted land/caves  surface land/caves\n", Name);
            for (int L = Top; L >= 0; L--) { printf("   %5d  %6d / %-6d   %6d / %-6d\n", L, A.Wanted[L], B.Wanted[L], A.Surface[L], B.Surface[L]); WA += A.Wanted[L]; WB += B.Wanted[L]; SA += A.Surface[L]; SB += B.Surface[L]; }
            printf("   all    %6d / %-6d (%+.1f%%)   %6d / %-6d (%+.1f%%)\n", WA, WB, 100.0 * (WB - WA) / std::max(WA, 1), SA, SB, 100.0 * (SB - SA) / std::max(SA, 1));
        };
        FSite V0 = Valleys[std::min<int>(SiteIndex, (int)Valleys.size() - 1)];
        SystemCentre(P, V0.Dir, 5000, V0.Dir);
        const FColumn Col = ColumnAt(P, V0.Dir, Fine);
        double Cam[3]; Point(P, V0.Dir, Col.Land + 2.0, Cam);
        Run("camera 2 m above the valley", Cam);
        std::vector<FFoundCavern> Found;
        FindCellSites(P, V0.Dir, 8000, &Found, nullptr);
        const FFoundCavern* Pick = nullptr;
        for (auto& F : Found) if (!Pick || F.Site.RX > Pick->Site.RX) Pick = &F;
        if (Pick)
        {
            double D[3]; PosDir(P, Pick->Face, Pick->Site.C, D);
            Point(P, D, Pick->Site.Floor + Pick->Site.RZ * 0.6, Cam);
            const FColumn C2 = ColumnAt(P, D, Fine);
            char Name[128]; snprintf(Name, sizeof(Name), "camera in a tier-%u cavern %.0f m down", Pick->Tier, C2.Land - (Pick->Site.Floor + Pick->Site.RZ * 0.6));
            Run(Name, Cam);
        }
    }
    return 0;
}
