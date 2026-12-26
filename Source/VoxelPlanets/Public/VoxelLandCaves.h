// VoxelLandCaves.h - The caves' CPU side (Design/EditsAndCaves.md, "K2b as built"): the constants
// the shared cave code reads (VoxelLandCaves.ush; the shaders declare the same names in
// VoxelCaveParameters.ush), made from the planet's settings and bake, and the cave bake (the cave
// map's inputs per bake cell, packed two words a cell), made once per bake and warp and kept for
// the planet's densities.

#pragma once

#include "CoreMinimal.h"
#include "Templates/Function.h"

struct FVoxelLandBake;
struct FVoxelTerrestrialSettings;
struct FVoxelLandCaveBakeGPU;

/** The cave code's constants, named as VoxelLandCaves.ush reads them (FVoxelTerrestrialDensity's
 *  CPU sampler derives from this; VoxelLandGPU::GetCaveParameters copies it to the shaders, and
 *  Tools/CaveHarness/cave2_harness.cpp declares the same names with the same defaults). The
 *  defaults are K2a's look-test values; FVoxelCaveSettings exposes the ones worth tuning and
 *  VoxelLand::CaveConstantsFor fills them, the noise lattices in whole cave cells from metres.
 *  The cell counts below are for 64 m cells. */
struct FVoxelCaveConstants
{
    uint32 CaveOn = 0u;   // 0: no caves
    uint32 CaveSeed = 0x63617665u;
    uint32 CaveCellsPerBake = 24u;   // cave cells along a bake cell (at least 6)
    uint32 CaveLevelsMax = 3u;   // 1..4
    float CaveCellM = 64.0f;   // a cave cell at the face centre (m)
    float CaveKarstLo = 2.0f;   // the province's karst switch (above 1: none)
    float CaveKarstHi = 2.1f;
    float CaveReliefLoM = 40.0f;
    float CaveReliefHiM = 160.0f;
    float CaveTableShare = 0.2f;
    float CaveFloorClearM = 3.0f;
    float CaveBandDepthM = 140.0f;
    float CaveLevelM = 40.0f;
    float CaveLevelReliefM = 350.0f;
    float CaveCanyonShare = 0.55f;
    float CaveCrawlShare = 0.6f;
    float CaveCanyonReliefLoM = 500.0f;
    float CaveCanyonReliefHiM = 1200.0f;
    float CaveTrunkFlowLo = 26.0f;
    float CaveTrunkFlowHi = 32.0f;
    float CaveTrunkGain = 1.0f;
    float CaveEntranceShare = 0.9f;
    uint32 CavePassageCells = 5u;   // noise lattices, in cave cells (VoxelLand::CaveConstantsFor from metres)
    uint32 CaveWarpCells = 10u;
    uint32 CaveWarpFineCells = 2u;
    uint32 CaveWidthCells = 3u;
    uint32 CaveStyleCells = 6u;
    float CaveWarpAmount = 0.45f;
    float CaveWarpFineAmount = 0.12f;
    float CavePassageOctave = 0.45f;
    float CavePassageWidthM = 4.5f;
    float CaveMinHalfM = 2.5f;   // the narrowest passage half-width (a crawl's half-height 0.8, a slot's half-width 0.6 of it)
    float CaveWidthSpread = 0.45f;
    float CaveWidthMaxFactor = 2.4f;
    float CaveGradFloor = 0.5f;
    float CaveTubeAspect = 0.8f;
    float CaveFloorFill = 0.55f;
    float CaveCrawlWidth = 2.2f;
    float CaveCrawlAspect = 0.32f;
    float CaveCanyonDepth = 2.5f;
    float CaveCanyonWidth = 0.38f;
    uint32 CaveTiltCells = 64u;
    uint32 CaveWanderCells = 6u;
    uint32 CaveWanderRegionCells = 40u;
    float CaveTiltM = 18.0f;
    float CaveWanderM = 7.0f;
    float CaveWanderRegionMax = 3.0f;
    float CaveSlopeMax = 1.0f;
    uint32 CaveConnectCells = 12u;
    uint32 CaveMouthCells = 16u;
    uint32 CaveSystemCells = 40u;
    float CaveConnectShare = 0.45f;
    float CaveMouthOpenShare = 0.15f;
    float CaveSystemShare = 0.5f;
    float CaveWallIncisionLoM = 20.0f;
    float CaveWallIncisionHiM = 160.0f;
    float CaveWallOpenShare = 0.5f;
    uint32 CaveCavernCells0 = 8u;
    uint32 CaveCavernCells1 = 32u;
    uint32 CaveCavernCells2 = 128u;
    float CaveCavernRadius0 = 12.0f;
    float CaveCavernRadius1 = 28.0f;
    float CaveCavernRadius2 = 80.0f;
    float CaveCavernShare0 = 0.8f;
    float CaveCavernShare1 = 0.7f;
    float CaveCavernShare2 = 0.5f;
    float CaveCavernSquashMin = 0.35f;
    float CaveCavernSquashMax = 0.6f;
    float CaveCavernWarp = 0.22f;
    float CaveCavernBlendM = 4.0f;
    float CaveCavernReliefShare = 0.15f;
    float CaveCavernReliefMaxM = 40.0f;
    float CaveRubbleM = 1.5f;
    uint32 CaveEntranceCells = 24u;
    float CaveRampDepthM = 70.0f;
    float CaveRampReliefMaxM = 450.0f;
    float CaveRampSlope = 0.6f;
    float CaveRampHillM = 80.0f;
    float CaveSinkholeRadiusM = 22.0f;
    float CaveSinkholeLobes = 0.25f;
    float CaveCoverM = 15.0f;
    float CaveCoverSlope = 0.4f;
    float CaveDeepCellM = 4.0f;
    float CaveDepthM = 500.0f;
    float CaveShallowDepthM = 150.0f;
    float CaveBandSlackM = 300.0f;
    float CaveMaxRadiusM = 120.0f;   // every cave is closed at footprints at or above it (VoxelLand::CaveConstantsFor)
    float CaveEdgeCells = 6.0f;
    uint32 CaveRoughOctaves = 6u;
    float CaveRoughRidge = 0.7f;
    float CaveRidgeWaveM = 20.0f;
    float CaveRoughShare = 0.3f;
    float CaveRoughWave = 2.5f;
    float CaveBeddingM = 0.45f;
    float CaveBeddingWaveM = 2.2f;
    float CaveBlendM = 1.5f;
    uint32 CaveSeaCells = 8u;
    float CaveSeaShare = 0.55f;
    float CaveSeaCoastM = 60.0f;
    float CaveSeaReliefM = 150.0f;
    float CaveSeaRadiusM = 5.0f;
    float CaveSeaTall = 1.6f;
    float CaveSeaZM = 1.5f;
    float CaveSeaFloorM = -2.0f;   // below sea level: the sea comes in
    float CaveSeaLengthM = 220.0f;
    float CaveSeaRoofM = 4.0f;
    float CaveSeaCoverM = 70.0f;
};

/** A planet's cave bake (VoxelLandCaves.ush VOXEL_CAVE_WORD): per padded bake cell, the land's
 *  height at the cell's centre (with a one-cell footprint), and the local base, drainage, relief
 *  and province, two words a cell. Immutable once made; shared by the planet's densities and kept
 *  with the bake while its key holds (VoxelLand::GetCaveBake). */
struct VOXELPLANETS_API FVoxelLandCaveBake
{
    FVoxelLandCaveBake();
    ~FVoxelLandCaveBake();
    FVoxelLandCaveBake(const FVoxelLandCaveBake&) = delete;
    FVoxelLandCaveBake& operator=(const FVoxelLandCaveBake&) = delete;

    uint32 Key = 0;               // VoxelLand::CaveBakeKey
    int32 N = 0;                  // the bake's
    TArray<uint32> Words;         // 2 x FVoxelLandBake::NumCells()
    double BuildSeconds = 0.0;

    /** The GPU copy (render thread; uploaded on first use, released on the render thread). */
    TSharedPtr<FVoxelLandCaveBakeGPU, ESPMode::ThreadSafe> GPU;
};

namespace VoxelLand
{
    /** The cave constants for the planet's settings (FVoxelTerrestrialSettings::Caves) and bake:
     *  the cave cell a whole fraction of the bake cell (at least 6 a cell), every noise lattice a
     *  whole number of cave cells, the karst switch at the province above which KarstCoverage of
     *  the land lies (FVoxelLandBake::ProvinceThreshold). CaveOn 0 when the caves are off. */
    VOXELPLANETS_API FVoxelCaveConstants CaveConstantsFor(const FVoxelTerrestrialSettings& Settings, const FVoxelLandBake& Bake);

    /** The key of the cave bake for these settings and bake: the bake's key and size, the seed,
     *  the sampling warp and the land's sample settings (what the cave bake is made from: the
     *  land's height, FVoxelTerrestrialSettings::GetSettingsHash). */
    VOXELPLANETS_API uint32 CaveBakeKey(const FVoxelTerrestrialSettings& Settings, const FVoxelLandBake& Bake);

    /** The cave bake for Key on Bake: the one it keeps (FVoxelLandBake::Caves) if its key
     *  matches, else Build's (made under the bake's CaveLock, so densities built together make it
     *  once), then kept there. Any thread. */
    VOXELPLANETS_API TSharedPtr<const FVoxelLandCaveBake, ESPMode::ThreadSafe> GetCaveBake(const FVoxelLandBake& Bake, uint32 Key,
        TFunctionRef<TSharedPtr<FVoxelLandCaveBake, ESPMode::ThreadSafe>()> Build);
}
