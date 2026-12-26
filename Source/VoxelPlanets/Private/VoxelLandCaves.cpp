#include "VoxelLandCaves.h"
#include "VoxelLandBake.h"
#include "VoxelLandSettings.h"
#include "VoxelLandGPU.h"
#include "VoxelDensityGPU.h"
#include "VoxelGPUCommon.h"
#include "VoxelPlanets.h"
#include "RenderingThread.h"
#include "Misc/ScopeLock.h"
#include "ProfilingDebugging/CpuProfilerTrace.h"

FVoxelLandCaveBake::FVoxelLandCaveBake()
    : GPU(MakeShared<FVoxelLandCaveBakeGPU, ESPMode::ThreadSafe>())
{
}

FVoxelLandCaveBake::~FVoxelLandCaveBake()
{
    // The GPU copy is released on the render thread, which made it.
    if (GPU.IsValid())
    {
        TSharedPtr<FVoxelLandCaveBakeGPU, ESPMode::ThreadSafe> Resource = MoveTemp(GPU);
        ENQUEUE_RENDER_COMMAND(VoxelLandReleaseCaveBake)([Resource](FRHICommandListImmediate&) mutable
            {
                Resource.Reset();
            });
    }
}

uint32 FVoxelCaveSettings::GetHash() const
{
    uint32 H = ::GetTypeHash(bEnabled);
    H = HashCombine(H, ::GetTypeHash(Levels));
    for (const double V : { CaveCell, LevelSpacing, ReliefPerLevel, WaterTableShare, BandDepth, KarstCoverage, ReliefMin, ReliefFull,
        SystemSize, SystemShare, PassageWavelength, PassageHalfWidth, MinimumHalfWidth, WidthSpread, TrunkWidening, CrawlShare, CanyonShare, Wander, Tilt,
        ConnectorShare, SmallCavernRadius, MediumCavernRadius, LargeCavernRadius, SmallCavernSpacing, MediumCavernSpacing, LargeCavernSpacing,
        SmallCavernChance, MediumCavernChance, LargeCavernChance, EntranceSpacing, EntranceChance, RampDepth, SinkholeRadius,
        OpenPatchShare, ValleyMouthShare, SeaCaveChance, SeaCaveSize, SeaCaveSpacing, MeshedDepth, ShallowMeshedDepth, DeepFootprint,
        Cover, CoverSlope, Roughness, BeddingLedge, Blend })
    {
        H = HashCombine(H, ::GetTypeHash(V));
    }
    return H;
}

FVoxelCaveConstants VoxelLand::CaveConstantsFor(const FVoxelTerrestrialSettings& Settings, const FVoxelLandBake& Bake)
{
    const FVoxelCaveSettings& S = Settings.Caves;
    FVoxelCaveConstants C;
    C.CaveOn = S.bEnabled && Bake.N > 0 ? 1u : 0u;
    C.CaveSeed = HashCombine(::GetTypeHash(Settings.Seed), 0x63617665u);
    // The cave cell: a whole fraction of the bake cell, at least six a cell.
    const double BakeCellM = VoxelLand::CellArc(Bake.SeaRadius, Bake.N) * 0.01;
    const int32 M = FMath::Max(6, FMath::RoundToInt32(BakeCellM / FMath::Max(S.CaveCell, 8.0)));
    C.CaveCellsPerBake = (uint32)M;
    C.CaveCellM = (float)(BakeCellM / (double)M);
    // A length (m) as a whole number of cave cells (every noise lattice is: exact lattice indices).
    const double CellM = (double)C.CaveCellM;
    auto Cells = [CellM](double Metres) -> uint32 { return (uint32)FMath::Max(1, FMath::RoundToInt32(Metres / CellM)); };

    // The levels and the band.
    C.CaveLevelsMax = (uint32)FMath::Clamp(S.Levels, 1, 4);
    C.CaveLevelM = (float)FMath::Max(S.LevelSpacing, 5.0);
    C.CaveLevelReliefM = (float)FMath::Max(S.ReliefPerLevel, 10.0);
    C.CaveTableShare = (float)FMath::Clamp(S.WaterTableShare, 0.0, 1.0);
    C.CaveBandDepthM = (float)FMath::Max(S.BandDepth, 20.0);
    // Karst where the province is above the threshold for KarstCoverage of the land (as the
    // strata's switch), over a band of +-0.03.
    const float Threshold = Bake.ProvinceThreshold(FMath::Clamp(S.KarstCoverage, 0.0, 1.0));
    if (Threshold <= 1.0f)
    {
        C.CaveKarstLo = Threshold - 0.03f;
        C.CaveKarstHi = Threshold + 0.03f;
    }
    else
    {
        C.CaveKarstLo = 2.0f;
        C.CaveKarstHi = 2.1f;
    }
    C.CaveReliefLoM = (float)FMath::Max(S.ReliefMin, 0.0);
    C.CaveReliefHiM = (float)FMath::Max(S.ReliefFull, (double)C.CaveReliefLoM + 1.0);
    C.CaveSystemCells = Cells(FMath::Max(S.SystemSize, 200.0));
    C.CaveSystemShare = (float)FMath::Clamp(S.SystemShare, 0.0, 1.0);

    // Passages: the noise and its warps scale with the passage wavelength (K2a: 320, 640, 128,
    // the width's variation 192, the section mix 384).
    const double Wave = FMath::Max(S.PassageWavelength, 2.0 * CellM);
    C.CavePassageCells = Cells(Wave);
    C.CaveWarpCells = Cells(Wave * 2.0);
    C.CaveWarpFineCells = Cells(Wave * 0.4);
    C.CaveWidthCells = Cells(Wave * 0.6);
    C.CaveStyleCells = Cells(Wave * 1.2);
    C.CavePassageWidthM = (float)FMath::Max(S.PassageHalfWidth, 0.5);
    C.CaveMinHalfM = (float)FMath::Clamp(S.MinimumHalfWidth, 0.5, (double)C.CavePassageWidthM);
    C.CaveWidthSpread = (float)FMath::Clamp(S.WidthSpread, 0.0, 1.5);
    C.CaveTrunkGain = (float)FMath::Max(S.TrunkWidening, 0.0);
    C.CaveCrawlShare = (float)FMath::Clamp(S.CrawlShare, 0.0, 1.0);
    C.CaveCanyonShare = (float)FMath::Clamp(S.CanyonShare, 0.0, 1.0);

    // The levels' altitudes.
    C.CaveTiltCells = Cells(4000.0);
    C.CaveWanderCells = Cells(384.0);
    C.CaveWanderRegionCells = Cells(2500.0);
    C.CaveTiltM = (float)FMath::Max(S.Tilt, 0.0);
    C.CaveWanderM = (float)FMath::Max(S.Wander, 0.0);

    // Connectors and mouths.
    C.CaveConnectCells = Cells(768.0);
    C.CaveMouthCells = Cells(1000.0);
    C.CaveConnectShare = (float)FMath::Clamp(S.ConnectorShare, 0.0, 1.0);
    C.CaveMouthOpenShare = (float)FMath::Clamp(S.OpenPatchShare, 0.0, 1.0);
    C.CaveWallOpenShare = (float)FMath::Clamp(S.ValleyMouthShare, 0.0, 1.0);

    // Caverns.
    C.CaveCavernCells0 = Cells(FMath::Max(S.SmallCavernSpacing, 4.0 * S.SmallCavernRadius));
    C.CaveCavernCells1 = Cells(FMath::Max(S.MediumCavernSpacing, 4.0 * S.MediumCavernRadius));
    C.CaveCavernCells2 = Cells(FMath::Max(S.LargeCavernSpacing, 4.0 * S.LargeCavernRadius));
    C.CaveCavernRadius0 = (float)FMath::Max(S.SmallCavernRadius, 2.0);
    C.CaveCavernRadius1 = (float)FMath::Max(S.MediumCavernRadius, 2.0);
    C.CaveCavernRadius2 = (float)FMath::Max(S.LargeCavernRadius, 2.0);
    C.CaveCavernShare0 = (float)FMath::Clamp(S.SmallCavernChance, 0.0, 1.0);
    C.CaveCavernShare1 = (float)FMath::Clamp(S.MediumCavernChance, 0.0, 1.0);
    C.CaveCavernShare2 = (float)FMath::Clamp(S.LargeCavernChance, 0.0, 1.0);

    // Entrances.
    C.CaveEntranceCells = Cells(FMath::Max(S.EntranceSpacing, 128.0));
    C.CaveEntranceShare = (float)FMath::Clamp(S.EntranceChance, 0.0, 1.0);
    C.CaveRampDepthM = (float)FMath::Max(S.RampDepth, 0.0);
    C.CaveSinkholeRadiusM = (float)FMath::Max(S.SinkholeRadius, 2.0);

    // Sea caves.
    C.CaveSeaCells = Cells(FMath::Max(S.SeaCaveSpacing, 64.0));
    C.CaveSeaShare = (float)FMath::Clamp(S.SeaCaveChance, 0.0, 1.0);
    C.CaveSeaRadiusM = (float)FMath::Max(S.SeaCaveSize, 1.0);

    // Meshed depth, cover, detail.
    C.CaveDepthM = (float)FMath::Max(S.MeshedDepth, 0.0);
    C.CaveShallowDepthM = (float)FMath::Max(S.ShallowMeshedDepth, 0.0);
    C.CaveDeepCellM = (float)FMath::Max(S.DeepFootprint, 0.0);
    C.CaveCoverM = (float)FMath::Max(S.Cover, 0.0);
    C.CaveCoverSlope = (float)FMath::Clamp(S.CoverSlope, 0.05, 1.0);
    C.CaveRoughShare = (float)FMath::Clamp(S.Roughness, 0.0, 1.0);
    C.CaveBeddingM = (float)FMath::Max(S.BeddingLedge, 0.0);
    C.CaveBlendM = (float)FMath::Max(S.Blend, 0.0);

    // The largest feature: every cave is closed at footprints at or above it (the two-cell rule
    // closes a size at one cell).
    C.CaveMaxRadiusM = FMath::Max(FMath::Max3(C.CaveCavernRadius2 * 1.3f * C.CaveCavernSquashMax, C.CaveCavernRadius1 * 1.3f * C.CaveCavernSquashMax,
        C.CavePassageWidthM * (1.0f + C.CaveTrunkGain) * C.CaveWidthMaxFactor * C.CaveCrawlAspect),
        FMath::Max(C.CaveSeaRadiusM * 1.4f, C.CavePassageWidthM * 2.0f));
    return C;
}

uint32 VoxelLand::CaveBakeKey(const FVoxelTerrestrialSettings& Settings, const FVoxelLandBake& Bake)
{
    // 2: K2b's (the land's height at each cell's centre). The land's sample settings are in it
    // (the height is the land chain's), the caves' own settings are not (they don't change it).
    FVoxelTerrestrialSettings Land = Settings;
    Land.Caves = FVoxelCaveSettings();
    uint32 H = HashCombine(0x43415645u, 2u);
    H = HashCombine(H, Bake.Key);
    H = HashCombine(H, ::GetTypeHash(Bake.N));
    H = HashCombine(H, ::GetTypeHash(Bake.SeaRadius));
    H = HashCombine(H, Land.GetSettingsHash());
    return H;
}

TSharedPtr<const FVoxelLandCaveBake, ESPMode::ThreadSafe> VoxelLand::GetCaveBake(const FVoxelLandBake& Bake, uint32 Key,
    TFunctionRef<TSharedPtr<FVoxelLandCaveBake, ESPMode::ThreadSafe>()> Build)
{
    FScopeLock Lock(&Bake.CaveLock);
    if (Bake.Caves.IsValid() && Bake.Caves->Key == Key) return Bake.Caves;
    TSharedPtr<FVoxelLandCaveBake, ESPMode::ThreadSafe> Made = Build();
    if (!Made.IsValid()) return nullptr;
    Made->Key = Key;
    Bake.Caves = Made;
    return Made;
}

FVoxelCaveShaderParameters VoxelLandGPU::GetCaveParameters(FRDGBuilder& GraphBuilder, const FVoxelDensityGPUData& Density)
{
    TRACE_CPUPROFILER_EVENT_SCOPE(VoxelLandGPU::GetCaveParameters);
    FVoxelCaveShaderParameters Parameters;
    const FVoxelCaveConstants& C = Density.Caves;
    Parameters.CaveOn = C.CaveOn;
    Parameters.CaveSeed = C.CaveSeed;
    Parameters.CaveCellsPerBake = C.CaveCellsPerBake;
    Parameters.CaveLevelsMax = C.CaveLevelsMax;
    Parameters.CaveCellM = C.CaveCellM;
    Parameters.CaveKarstLo = C.CaveKarstLo;
    Parameters.CaveKarstHi = C.CaveKarstHi;
    Parameters.CaveReliefLoM = C.CaveReliefLoM;
    Parameters.CaveReliefHiM = C.CaveReliefHiM;
    Parameters.CaveTableShare = C.CaveTableShare;
    Parameters.CaveFloorClearM = C.CaveFloorClearM;
    Parameters.CaveBandDepthM = C.CaveBandDepthM;
    Parameters.CaveLevelM = C.CaveLevelM;
    Parameters.CaveLevelReliefM = C.CaveLevelReliefM;
    Parameters.CaveCanyonShare = C.CaveCanyonShare;
    Parameters.CaveCrawlShare = C.CaveCrawlShare;
    Parameters.CaveCanyonReliefLoM = C.CaveCanyonReliefLoM;
    Parameters.CaveCanyonReliefHiM = C.CaveCanyonReliefHiM;
    Parameters.CaveTrunkFlowLo = C.CaveTrunkFlowLo;
    Parameters.CaveTrunkFlowHi = C.CaveTrunkFlowHi;
    Parameters.CaveTrunkGain = C.CaveTrunkGain;
    Parameters.CaveEntranceShare = C.CaveEntranceShare;
    Parameters.CavePassageCells = C.CavePassageCells;
    Parameters.CaveWarpCells = C.CaveWarpCells;
    Parameters.CaveWarpFineCells = C.CaveWarpFineCells;
    Parameters.CaveWidthCells = C.CaveWidthCells;
    Parameters.CaveStyleCells = C.CaveStyleCells;
    Parameters.CaveWarpAmount = C.CaveWarpAmount;
    Parameters.CaveWarpFineAmount = C.CaveWarpFineAmount;
    Parameters.CavePassageOctave = C.CavePassageOctave;
    Parameters.CavePassageWidthM = C.CavePassageWidthM;
    Parameters.CaveMinHalfM = C.CaveMinHalfM;
    Parameters.CaveWidthSpread = C.CaveWidthSpread;
    Parameters.CaveWidthMaxFactor = C.CaveWidthMaxFactor;
    Parameters.CaveGradFloor = C.CaveGradFloor;
    Parameters.CaveTubeAspect = C.CaveTubeAspect;
    Parameters.CaveFloorFill = C.CaveFloorFill;
    Parameters.CaveCrawlWidth = C.CaveCrawlWidth;
    Parameters.CaveCrawlAspect = C.CaveCrawlAspect;
    Parameters.CaveCanyonDepth = C.CaveCanyonDepth;
    Parameters.CaveCanyonWidth = C.CaveCanyonWidth;
    Parameters.CaveTiltCells = C.CaveTiltCells;
    Parameters.CaveWanderCells = C.CaveWanderCells;
    Parameters.CaveWanderRegionCells = C.CaveWanderRegionCells;
    Parameters.CaveTiltM = C.CaveTiltM;
    Parameters.CaveWanderM = C.CaveWanderM;
    Parameters.CaveWanderRegionMax = C.CaveWanderRegionMax;
    Parameters.CaveSlopeMax = C.CaveSlopeMax;
    Parameters.CaveConnectCells = C.CaveConnectCells;
    Parameters.CaveMouthCells = C.CaveMouthCells;
    Parameters.CaveSystemCells = C.CaveSystemCells;
    Parameters.CaveConnectShare = C.CaveConnectShare;
    Parameters.CaveMouthOpenShare = C.CaveMouthOpenShare;
    Parameters.CaveSystemShare = C.CaveSystemShare;
    Parameters.CaveWallIncisionLoM = C.CaveWallIncisionLoM;
    Parameters.CaveWallIncisionHiM = C.CaveWallIncisionHiM;
    Parameters.CaveWallOpenShare = C.CaveWallOpenShare;
    Parameters.CaveCavernCells0 = C.CaveCavernCells0;
    Parameters.CaveCavernCells1 = C.CaveCavernCells1;
    Parameters.CaveCavernCells2 = C.CaveCavernCells2;
    Parameters.CaveCavernRadius0 = C.CaveCavernRadius0;
    Parameters.CaveCavernRadius1 = C.CaveCavernRadius1;
    Parameters.CaveCavernRadius2 = C.CaveCavernRadius2;
    Parameters.CaveCavernShare0 = C.CaveCavernShare0;
    Parameters.CaveCavernShare1 = C.CaveCavernShare1;
    Parameters.CaveCavernShare2 = C.CaveCavernShare2;
    Parameters.CaveCavernSquashMin = C.CaveCavernSquashMin;
    Parameters.CaveCavernSquashMax = C.CaveCavernSquashMax;
    Parameters.CaveCavernWarp = C.CaveCavernWarp;
    Parameters.CaveCavernBlendM = C.CaveCavernBlendM;
    Parameters.CaveCavernReliefShare = C.CaveCavernReliefShare;
    Parameters.CaveCavernReliefMaxM = C.CaveCavernReliefMaxM;
    Parameters.CaveRubbleM = C.CaveRubbleM;
    Parameters.CaveEntranceCells = C.CaveEntranceCells;
    Parameters.CaveRampDepthM = C.CaveRampDepthM;
    Parameters.CaveRampReliefMaxM = C.CaveRampReliefMaxM;
    Parameters.CaveRampSlope = C.CaveRampSlope;
    Parameters.CaveRampHillM = C.CaveRampHillM;
    Parameters.CaveSinkholeRadiusM = C.CaveSinkholeRadiusM;
    Parameters.CaveSinkholeLobes = C.CaveSinkholeLobes;
    Parameters.CaveCoverM = C.CaveCoverM;
    Parameters.CaveCoverSlope = C.CaveCoverSlope;
    Parameters.CaveDeepCellM = C.CaveDeepCellM;
    Parameters.CaveDepthM = C.CaveDepthM;
    Parameters.CaveShallowDepthM = C.CaveShallowDepthM;
    Parameters.CaveBandSlackM = C.CaveBandSlackM;
    Parameters.CaveMaxRadiusM = C.CaveMaxRadiusM;
    Parameters.CaveEdgeCells = C.CaveEdgeCells;
    Parameters.CaveRoughOctaves = C.CaveRoughOctaves;
    Parameters.CaveRoughRidge = C.CaveRoughRidge;
    Parameters.CaveRidgeWaveM = C.CaveRidgeWaveM;
    Parameters.CaveRoughShare = C.CaveRoughShare;
    Parameters.CaveRoughWave = C.CaveRoughWave;
    Parameters.CaveBeddingM = C.CaveBeddingM;
    Parameters.CaveBeddingWaveM = C.CaveBeddingWaveM;
    Parameters.CaveBlendM = C.CaveBlendM;
    Parameters.CaveSeaCells = C.CaveSeaCells;
    Parameters.CaveSeaShare = C.CaveSeaShare;
    Parameters.CaveSeaCoastM = C.CaveSeaCoastM;
    Parameters.CaveSeaReliefM = C.CaveSeaReliefM;
    Parameters.CaveSeaRadiusM = C.CaveSeaRadiusM;
    Parameters.CaveSeaTall = C.CaveSeaTall;
    Parameters.CaveSeaZM = C.CaveSeaZM;
    Parameters.CaveSeaFloorM = C.CaveSeaFloorM;
    Parameters.CaveSeaLengthM = C.CaveSeaLengthM;
    Parameters.CaveSeaRoofM = C.CaveSeaRoofM;
    Parameters.CaveSeaCoverM = C.CaveSeaCoverM;
    const FVoxelLandCaveBake* Caves = Density.LandMode != 0 && C.CaveOn != 0u ? Density.LandCaves.Get() : nullptr;
    if (Caves && Caves->GPU.IsValid() && Caves->Words.Num() > 0)
    {
        // Uploaded once per cave bake (shared by the planet's densities).
        FVoxelLandCaveBakeGPU& Resource = *Caves->GPU;
        if (!Resource.Words.IsValid())
        {
            Resource.Words = GraphBuilder.ConvertToExternalBuffer(
                VoxelGPUCommon::UploadStructuredBuffer(GraphBuilder, TEXT("Voxel.LandCaveBake"), MakeConstArrayView(Caves->Words)));
        }
        Parameters.CaveBake = GraphBuilder.CreateSRV(GraphBuilder.RegisterExternalBuffer(Resource.Words));
    }
    else
    {
        Parameters.CaveOn = 0u;
        Parameters.CaveBake = GraphBuilder.CreateSRV(VoxelGPUCommon::UploadStructuredBuffer<uint32>(GraphBuilder, TEXT("Voxel.LandCaveBakeNone"), TConstArrayView<uint32>()));
    }
    return Parameters;
}
