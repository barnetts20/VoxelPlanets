// VoxelLandGPU.h - The land bake on the GPU for sampling (VoxelLandSample.ush): its buffers,
// uploaded once per bake on the render thread, and the shader parameters every pass that
// evaluates the density binds (the density check, the brick mesher, the ocean pages); and the
// caves' (the cave bake and constants, for the passes that carve them). Private to the module: it
// pulls in the render graph headers.

#pragma once

#include "CoreMinimal.h"
#include "RenderGraphBuilder.h"
#include "RenderGraphResources.h"
#include "ShaderParameterMacros.h"

struct FVoxelDensityGPUData;

/** The GPU copy of an FVoxelLandBake (render thread only). The heights, the tan table, the
 *  drainage and the landform are the density's; the attributes, the plates and the lake levels are
 *  uploaded only for the land debug views. */
struct FVoxelLandBakeGPU
{
    TRefCountPtr<FRDGPooledBuffer> Height;
    TRefCountPtr<FRDGPooledBuffer> TanTable;
    TRefCountPtr<FRDGPooledBuffer> Attr;     // two cells per word
    TRefCountPtr<FRDGPooledBuffer> Plates;
    TRefCountPtr<FRDGPooledBuffer> Flow;     // two cells per word (f16)
    TRefCountPtr<FRDGPooledBuffer> Form;     // two cells per word (the landform)
    TRefCountPtr<FRDGPooledBuffer> Relief;   // four cells per word (the local relief)
    TRefCountPtr<FRDGPooledBuffer> Province; // four cells per word (the province, T4c)
    TRefCountPtr<FRDGPooledBuffer> Water;
    TRefCountPtr<FRDGPooledBuffer> WaterMap;     // WM2: FVoxelLandBake::WaterMap
    TRefCountPtr<FRDGPooledBuffer> WaterLevel;   // and WaterBodyLevel
};

/** T5c: the GPU copy of an FVoxelLandClimateField (render thread only): its entries. */
struct FVoxelLandClimateGPU
{
    TRefCountPtr<FRDGPooledBuffer> Entries;
};

/** The GPU copy of an FVoxelLandRiverSet (render thread only): its tiles and data. */
struct FVoxelLandRiverGPU
{
    TRefCountPtr<FRDGPooledBuffer> Tiles;
    TRefCountPtr<FRDGPooledBuffer> Data;
};

/** The GPU copy of an FVoxelLandNoiseSet (render thread only): its chain's words. */
struct FVoxelLandNoiseGPU
{
    TRefCountPtr<FRDGPooledBuffer> Words;
};

/** The GPU copy of an FVoxelLandCaveBake (render thread only): its words. */
struct FVoxelLandCaveBakeGPU
{
    TRefCountPtr<FRDGPooledBuffer> Words;
};

/** Declared in the shader by VoxelLandParameters.ush, read by VoxelLandSample.ush and the land
 *  branch of VoxelDensitySample.ush. Included flat in a pass's parameters
 *  (SHADER_PARAMETER_STRUCT_INCLUDE). */
BEGIN_SHADER_PARAMETER_STRUCT(FVoxelLandShaderParameters, )
    SHADER_PARAMETER(uint32, LandMode)
    SHADER_PARAMETER_RDG_BUFFER_SRV(StructuredBuffer<float>, LandHeight)
    SHADER_PARAMETER_RDG_BUFFER_SRV(StructuredBuffer<float2>, LandTanTable)
    SHADER_PARAMETER_RDG_BUFFER_SRV(StructuredBuffer<uint>, LandFlow)
    SHADER_PARAMETER_RDG_BUFFER_SRV(StructuredBuffer<uint>, LandForm)
    SHADER_PARAMETER_RDG_BUFFER_SRV(StructuredBuffer<uint>, LandRelief)
    SHADER_PARAMETER_RDG_BUFFER_SRV(StructuredBuffer<uint>, LandProvince)
    SHADER_PARAMETER_RDG_BUFFER_SRV(StructuredBuffer<uint>, LandRiverTiles)
    SHADER_PARAMETER_RDG_BUFFER_SRV(StructuredBuffer<float>, LandRiverData)
    SHADER_PARAMETER_RDG_BUFFER_SRV(StructuredBuffer<uint>, LandNoise)
    SHADER_PARAMETER(uint32, LandN)
    SHADER_PARAMETER(uint32, LandPad)
    SHADER_PARAMETER(uint32, LandHasFlow)
    SHADER_PARAMETER(uint32, LandHasForm)
    SHADER_PARAMETER(float, LandCellM)
    SHADER_PARAMETER(uint32, LandWarpOctaves)
    SHADER_PARAMETER(float, LandWarpInvNorm)
    SHADER_PARAMETER(float, LandWarpAmplitude)
    SHADER_PARAMETER(float, LandDetailAmplitude)
    SHADER_PARAMETER(FVector2f, LandHeightOffset)
    SHADER_PARAMETER(float, LandGullyStrength)
    SHADER_PARAMETER(uint32, LandGullyOctaves)
    SHADER_PARAMETER(float, LandGullyFlowGain)
    SHADER_PARAMETER(float, LandGullyDetail)
    SHADER_PARAMETER(uint32, LandGullySeed)
    SHADER_PARAMETER(float, LandHillRelief)
    SHADER_PARAMETER(FVector2f, LandHillFrequency)
    SHADER_PARAMETER(uint32, LandHillOctaves)
    SHADER_PARAMETER(uint32, LandHillSeed)
    SHADER_PARAMETER(float, LandPeakStrength)
    SHADER_PARAMETER(float, LandPeakTexelsPerCell)
    SHADER_PARAMETER(uint32, LandPeakSeed)
    SHADER_PARAMETER(float, LandPeakSpacingM)
    SHADER_PARAMETER(float, LandPeakReliefM)
    SHADER_PARAMETER(float, LandPeakReliefStart)
    SHADER_PARAMETER(float, LandPeakReliefEnd)
    SHADER_PARAMETER(float, LandPeakMeanR)
    SHADER_PARAMETER(float, LandPeakMeanG)
    SHADER_PARAMETER(float, LandPeakScaleR)
    SHADER_PARAMETER(float, LandPeakScaleG)
    SHADER_PARAMETER(float, LandPeakScaleB)
    SHADER_PARAMETER(uint32, LandNoiseN)
    SHADER_PARAMETER(uint32, LandNoiseMips)
    SHADER_PARAMETER(uint32, LandDetailBase)
    SHADER_PARAMETER(uint32, LandDetailN)
    SHADER_PARAMETER(uint32, LandDetailMips)
    SHADER_PARAMETER(float, LandPeakDetailTexelsPerCell)
    SHADER_PARAMETER(float, LandDetailMeanHard)
    SHADER_PARAMETER(float, LandDetailMeanSoft)
    SHADER_PARAMETER(float, LandPeakDetailScaleHard)
    SHADER_PARAMETER(float, LandPeakDetailScaleSoft)
    SHADER_PARAMETER(float, LandPeakDetailFade)
    SHADER_PARAMETER(float, LandHillTexelsPerCell)
    SHADER_PARAMETER(uint32, LandHillBase)
    SHADER_PARAMETER(uint32, LandHillN)
    SHADER_PARAMETER(uint32, LandHillMips)
    SHADER_PARAMETER(float, LandHillScaleR)
    SHADER_PARAMETER(float, LandHillScaleG)
    SHADER_PARAMETER(float, LandHillScaleB)
    SHADER_PARAMETER(float, LandHillMeanR)
    SHADER_PARAMETER(float, LandHillMeanG)
    SHADER_PARAMETER(float, LandHillSpacingM)
    SHADER_PARAMETER(float, LandHillSwellTexelsPerCell)
    SHADER_PARAMETER(float, LandHillSwellM)
    SHADER_PARAMETER(float, LandHillSwellScaleG)
    SHADER_PARAMETER(float, LandHillDetailTexelsPerCell)
    SHADER_PARAMETER(float, LandHillDetailScaleHard)
    SHADER_PARAMETER(float, LandHillDetailScaleSoft)
    SHADER_PARAMETER(float, LandHillDetailFade)
    SHADER_PARAMETER(float, LandHillFoothill)
    SHADER_PARAMETER(float, LandStrataTexelsPerCell)
    SHADER_PARAMETER(uint32, LandStrataBase)
    SHADER_PARAMETER(uint32, LandStrataN)
    SHADER_PARAMETER(uint32, LandStrataMips)
    SHADER_PARAMETER(float, LandStrataScaleR)
    SHADER_PARAMETER(float, LandStrataScaleG)
    SHADER_PARAMETER(float, LandStrataScaleB)
    SHADER_PARAMETER(float, LandStrataMeanR)
    SHADER_PARAMETER(float, LandStrataMeanG)
    SHADER_PARAMETER(float, LandStrataSpacingM)
    SHADER_PARAMETER(float, LandStrataRelief)
    SHADER_PARAMETER(float, LandStrataFlat)
    SHADER_PARAMETER(float, LandStrataThreshold)
    SHADER_PARAMETER(float, LandStrataWidth)
    SHADER_PARAMETER(uint32, LandStrataSeed)
    SHADER_PARAMETER(float, LandStrataDetailTexelsPerCell)
    SHADER_PARAMETER(float, LandStrataDetailScaleHard)
    SHADER_PARAMETER(float, LandStrataDetailScaleSoft)
    SHADER_PARAMETER(float, LandStrataDetailFade)
    SHADER_PARAMETER(uint32, LandRiverTilesPerFace)
    SHADER_PARAMETER(float, LandRiverRadiusM)
    SHADER_PARAMETER(float, LandRiverWidthScale)
    SHADER_PARAMETER(float, LandRiverValleyScale)
    SHADER_PARAMETER_RDG_BUFFER_SRV(StructuredBuffer<float>, LandWater)   // R2: the lakes' levels (the debug views read them too)
    SHADER_PARAMETER(uint32, LandHasWater)
    SHADER_PARAMETER_RDG_BUFFER_SRV(StructuredBuffer<uint>, LandWaterMap)     // WM2: the coarse water map (VoxelLandWaterMap.ush)
    SHADER_PARAMETER_RDG_BUFFER_SRV(StructuredBuffer<float>, LandWaterLevel)  // its bodies' levels
    SHADER_PARAMETER(uint32, LandHasWaterMap)
    SHADER_PARAMETER(FVector4f, LandWaterShapeA)
    SHADER_PARAMETER(FVector4f, LandWaterShapeB)
    SHADER_PARAMETER(FVector4f, LandWaterShelf)
    SHADER_PARAMETER(float, LandRiverCarve)
    SHADER_PARAMETER(float, LandRiverDepthScale)
    SHADER_PARAMETER(float, LandRiverFloodplainScale)
    SHADER_PARAMETER(float, LandRiverMinLog2Area)
    SHADER_PARAMETER(float, LandLakeShoreBand)
    SHADER_PARAMETER(float, LandRiverMeander)
    SHADER_PARAMETER(float, LandRiverFalls)
    SHADER_PARAMETER(float, LandDetailTexelsPerCell)     // N1: the detail layer (VoxelLandDetail.ush)
    SHADER_PARAMETER(uint32, LandDetailScales)
    SHADER_PARAMETER(float, LandDetailMeanA)
    SHADER_PARAMETER(float, LandDetailScaleA)
    SHADER_PARAMETER(float, LandDetailScaleGain)
    SHADER_PARAMETER(float, LandDetailFade)
    SHADER_PARAMETER(uint32, LandDetailSeed)
    SHADER_PARAMETER_RDG_BUFFER_SRV(StructuredBuffer<float4>, LandClimate)   // T5c: the climate map (VoxelLandDunes.ush)
    SHADER_PARAMETER(uint32, LandHasClimate)
    SHADER_PARAMETER(float, LandClimateLapse)
    SHADER_PARAMETER(float, LandDuneTexelsPerCell)
    SHADER_PARAMETER(uint32, LandDuneBase)
    SHADER_PARAMETER(uint32, LandDuneN)
    SHADER_PARAMETER(uint32, LandDuneMips)
    SHADER_PARAMETER(float, LandDuneScaleR)
    SHADER_PARAMETER(float, LandDuneScaleG)
    SHADER_PARAMETER(float, LandDuneMeanR)
    SHADER_PARAMETER(float, LandDuneMeanG)
    SHADER_PARAMETER(float, LandDuneRelief)
    SHADER_PARAMETER(uint32, LandDuneSeed)
    SHADER_PARAMETER(float, LandDuneErgFrequency)
    SHADER_PARAMETER(float, LandDuneErgThreshold)
    SHADER_PARAMETER(float, LandDuneErgWidth)
    SHADER_PARAMETER(float, LandDuneReliefMax)
    SHADER_PARAMETER(float, LandDuneDetailTexelsPerCell)
    SHADER_PARAMETER(uint32, LandDuneDetailBase)
    SHADER_PARAMETER(uint32, LandDuneDetailN)
    SHADER_PARAMETER(uint32, LandDuneDetailMips)
    SHADER_PARAMETER(float, LandDuneDetailScale)
    SHADER_PARAMETER(float, LandDuneDetailMean)
    SHADER_PARAMETER(float, LandDuneDetailFade)
    SHADER_PARAMETER(float, LandGlacialTexelsPerCell)   // T5d: the glacial layer (VoxelLandPeaks.ush)
    SHADER_PARAMETER(uint32, LandGlacialBase)
    SHADER_PARAMETER(uint32, LandGlacialN)
    SHADER_PARAMETER(uint32, LandGlacialMips)
    SHADER_PARAMETER(float, LandGlacialScaleR)
    SHADER_PARAMETER(float, LandGlacialScaleG)
    SHADER_PARAMETER(float, LandGlacialScaleB)
    SHADER_PARAMETER(float, LandGlacialMeanR)
    SHADER_PARAMETER(float, LandGlacialMeanG)
    SHADER_PARAMETER(float, LandGlacialReliefM)
    SHADER_PARAMETER(float, LandGlacialStrength)
    SHADER_PARAMETER(uint32, LandGlacialSeed)
    SHADER_PARAMETER(float, LandGlacialSpacingM)
    SHADER_PARAMETER(float, LandGlacialCooling)
    SHADER_PARAMETER(float, LandGlacialDetailScaleHard)
    SHADER_PARAMETER(float, LandGlacialDetailScaleSoft)
    SHADER_PARAMETER(float, LandIceMaxThickness)   // T5d2: the ice sheets (VoxelLandIce.ush)
    SHADER_PARAMETER(float, LandIceBlend)
    SHADER_PARAMETER(float, LandIceSwellTexelsPerCell)
    SHADER_PARAMETER(uint32, LandIceBase)
    SHADER_PARAMETER(uint32, LandIceN)
    SHADER_PARAMETER(uint32, LandIceMips)
    SHADER_PARAMETER(float, LandIceMeanG)
    SHADER_PARAMETER(float, LandIceSwellM)
    SHADER_PARAMETER(uint32, LandIceSeed)
    SHADER_PARAMETER(float, LandIceSwellSpacingM)
    SHADER_PARAMETER(uint32, LandPolarBase)   // T5d3: the polar surfaces (VoxelLandPolar.ush)
    SHADER_PARAMETER(uint32, LandPolarN)
    SHADER_PARAMETER(uint32, LandPolarMips)
    SHADER_PARAMETER(uint32, LandPolarSeed)
    SHADER_PARAMETER(float, LandPolarCrevasseTexelsPerCell)
    SHADER_PARAMETER(float, LandPolarCrevasseM)
    SHADER_PARAMETER(float, LandPolarCrevasseMean)
    SHADER_PARAMETER(float, LandPolarCrevasseFade)
    SHADER_PARAMETER(float, LandPolarSastrugiTexelsPerCell)
    SHADER_PARAMETER(float, LandPolarSastrugiM)
    SHADER_PARAMETER(float, LandPolarSastrugiMean)
    SHADER_PARAMETER(float, LandPolarSastrugiFade)
    SHADER_PARAMETER(float, LandPolarPolygonTexelsPerCell)
    SHADER_PARAMETER(float, LandPolarPolygonM)
    SHADER_PARAMETER(float, LandPolarPolygonMean)
    SHADER_PARAMETER(float, LandPolarPolygonFade)
    SHADER_PARAMETER(float, LandPolarPermafrostT)
    SHADER_PARAMETER(float, LandPolarCrevasseTurn)
    SHADER_PARAMETER(float, LandPolarSastrugiTurn)
    SHADER_PARAMETER(uint32, LandPolarDuneBase)
    SHADER_PARAMETER(uint32, LandPolarDuneN)
    SHADER_PARAMETER(uint32, LandPolarDuneMips)
    SHADER_PARAMETER(float, LandPolarDuneTexelsPerCell)
    SHADER_PARAMETER(float, LandPolarDuneM)
    SHADER_PARAMETER(float, LandPolarDuneMean)
    SHADER_PARAMETER(float, LandPolarDuneFade)
END_SHADER_PARAMETER_STRUCT()

/** The caves' inputs (VoxelCaveParameters.ush; FVoxelCaveConstants, VoxelLandCaves.h, holds the
 *  same names): the cave bake and the constants. Included flat in the parameters of the passes
 *  that carve caves (the density check, the brick mesher's sample pass). */
BEGIN_SHADER_PARAMETER_STRUCT(FVoxelCaveShaderParameters, )
    SHADER_PARAMETER_RDG_BUFFER_SRV(StructuredBuffer<uint>, CaveBake)
    SHADER_PARAMETER(uint32, CaveOn)
    SHADER_PARAMETER(uint32, CaveSeed)
    SHADER_PARAMETER(uint32, CaveCellsPerBake)
    SHADER_PARAMETER(uint32, CaveLevelsMax)
    SHADER_PARAMETER(float, CaveCellM)
    SHADER_PARAMETER(float, CaveKarstLo)
    SHADER_PARAMETER(float, CaveKarstHi)
    SHADER_PARAMETER(float, CaveReliefLoM)
    SHADER_PARAMETER(float, CaveReliefHiM)
    SHADER_PARAMETER(float, CaveTableShare)
    SHADER_PARAMETER(float, CaveFloorClearM)
    SHADER_PARAMETER(float, CaveBandDepthM)
    SHADER_PARAMETER(float, CaveLevelM)
    SHADER_PARAMETER(float, CaveLevelReliefM)
    SHADER_PARAMETER(float, CaveCanyonShare)
    SHADER_PARAMETER(float, CaveCrawlShare)
    SHADER_PARAMETER(float, CaveCanyonReliefLoM)
    SHADER_PARAMETER(float, CaveCanyonReliefHiM)
    SHADER_PARAMETER(float, CaveTrunkFlowLo)
    SHADER_PARAMETER(float, CaveTrunkFlowHi)
    SHADER_PARAMETER(float, CaveTrunkGain)
    SHADER_PARAMETER(float, CaveEntranceShare)
    SHADER_PARAMETER(uint32, CavePassageCells)
    SHADER_PARAMETER(uint32, CaveWarpCells)
    SHADER_PARAMETER(uint32, CaveWarpFineCells)
    SHADER_PARAMETER(uint32, CaveWidthCells)
    SHADER_PARAMETER(uint32, CaveStyleCells)
    SHADER_PARAMETER(float, CaveWarpAmount)
    SHADER_PARAMETER(float, CaveWarpFineAmount)
    SHADER_PARAMETER(float, CavePassageOctave)
    SHADER_PARAMETER(float, CavePassageWidthM)
    SHADER_PARAMETER(float, CaveMinHalfM)
    SHADER_PARAMETER(float, CaveWidthSpread)
    SHADER_PARAMETER(float, CaveWidthMaxFactor)
    SHADER_PARAMETER(float, CaveGradFloor)
    SHADER_PARAMETER(float, CaveTubeAspect)
    SHADER_PARAMETER(float, CaveFloorFill)
    SHADER_PARAMETER(float, CaveCrawlWidth)
    SHADER_PARAMETER(float, CaveCrawlAspect)
    SHADER_PARAMETER(float, CaveCanyonDepth)
    SHADER_PARAMETER(float, CaveCanyonWidth)
    SHADER_PARAMETER(uint32, CaveTiltCells)
    SHADER_PARAMETER(uint32, CaveWanderCells)
    SHADER_PARAMETER(uint32, CaveWanderRegionCells)
    SHADER_PARAMETER(float, CaveTiltM)
    SHADER_PARAMETER(float, CaveWanderM)
    SHADER_PARAMETER(float, CaveWanderRegionMax)
    SHADER_PARAMETER(float, CaveSlopeMax)
    SHADER_PARAMETER(uint32, CaveConnectCells)
    SHADER_PARAMETER(uint32, CaveMouthCells)
    SHADER_PARAMETER(uint32, CaveSystemCells)
    SHADER_PARAMETER(float, CaveConnectShare)
    SHADER_PARAMETER(float, CaveMouthOpenShare)
    SHADER_PARAMETER(float, CaveSystemShare)
    SHADER_PARAMETER(float, CaveWallIncisionLoM)
    SHADER_PARAMETER(float, CaveWallIncisionHiM)
    SHADER_PARAMETER(float, CaveWallOpenShare)
    SHADER_PARAMETER(uint32, CaveCavernCells0)
    SHADER_PARAMETER(uint32, CaveCavernCells1)
    SHADER_PARAMETER(uint32, CaveCavernCells2)
    SHADER_PARAMETER(float, CaveCavernRadius0)
    SHADER_PARAMETER(float, CaveCavernRadius1)
    SHADER_PARAMETER(float, CaveCavernRadius2)
    SHADER_PARAMETER(float, CaveCavernShare0)
    SHADER_PARAMETER(float, CaveCavernShare1)
    SHADER_PARAMETER(float, CaveCavernShare2)
    SHADER_PARAMETER(float, CaveCavernSquashMin)
    SHADER_PARAMETER(float, CaveCavernSquashMax)
    SHADER_PARAMETER(float, CaveCavernWarp)
    SHADER_PARAMETER(float, CaveCavernBlendM)
    SHADER_PARAMETER(float, CaveCavernReliefShare)
    SHADER_PARAMETER(float, CaveCavernReliefMaxM)
    SHADER_PARAMETER(float, CaveRubbleM)
    SHADER_PARAMETER(uint32, CaveEntranceCells)
    SHADER_PARAMETER(float, CaveRampDepthM)
    SHADER_PARAMETER(float, CaveRampReliefMaxM)
    SHADER_PARAMETER(float, CaveRampSlope)
    SHADER_PARAMETER(float, CaveRampHillM)
    SHADER_PARAMETER(float, CaveSinkholeRadiusM)
    SHADER_PARAMETER(float, CaveSinkholeLobes)
    SHADER_PARAMETER(float, CaveCoverM)
    SHADER_PARAMETER(float, CaveCoverSlope)
    SHADER_PARAMETER(float, CaveDeepCellM)
    SHADER_PARAMETER(float, CaveDepthM)
    SHADER_PARAMETER(float, CaveShallowDepthM)
    SHADER_PARAMETER(float, CaveBandSlackM)
    SHADER_PARAMETER(float, CaveMaxRadiusM)
    SHADER_PARAMETER(float, CaveEdgeCells)
    SHADER_PARAMETER(uint32, CaveRoughOctaves)
    SHADER_PARAMETER(float, CaveRoughRidge)
    SHADER_PARAMETER(float, CaveRidgeWaveM)
    SHADER_PARAMETER(float, CaveRoughShare)
    SHADER_PARAMETER(float, CaveRoughWave)
    SHADER_PARAMETER(float, CaveBeddingM)
    SHADER_PARAMETER(float, CaveBeddingWaveM)
    SHADER_PARAMETER(float, CaveBlendM)
    SHADER_PARAMETER(uint32, CaveSeaCells)
    SHADER_PARAMETER(float, CaveSeaShare)
    SHADER_PARAMETER(float, CaveSeaCoastM)
    SHADER_PARAMETER(float, CaveSeaReliefM)
    SHADER_PARAMETER(float, CaveSeaRadiusM)
    SHADER_PARAMETER(float, CaveSeaTall)
    SHADER_PARAMETER(float, CaveSeaZM)
    SHADER_PARAMETER(float, CaveSeaFloorM)
    SHADER_PARAMETER(float, CaveSeaLengthM)
    SHADER_PARAMETER(float, CaveSeaRoofM)
    SHADER_PARAMETER(float, CaveSeaCoverM)
END_SHADER_PARAMETER_STRUCT()

/** The land debug views' inputs (VoxelLandDebug.ush, declared in VoxelBrickMesherGPU.usf):
 *  the view, the bake's attributes, the sea radius, and the plate model's inputs
 *  (VoxelLandPlates.ush). Included in the brick mesher's parameters, with the density's
 *  (FVoxelLandShaderParameters: the drainage and, from R2, the lake levels are there). */
BEGIN_SHADER_PARAMETER_STRUCT(FVoxelLandDebugParameters, )
    SHADER_PARAMETER(uint32, LandDebugMode)
    SHADER_PARAMETER_RDG_BUFFER_SRV(StructuredBuffer<uint>, LandAttr)
    SHADER_PARAMETER(FVector2f, LandDebugSeaRadius)
    SHADER_PARAMETER(uint32, LandDebugHasHydro)
    SHADER_PARAMETER(uint32, LandDebugHasAttr)      // 1 when LandAttr is the bake's (else a stand-in)
    SHADER_PARAMETER_RDG_BUFFER_SRV(StructuredBuffer<float>, LandPlates)
    SHADER_PARAMETER(uint32, LandPlateCount)
    SHADER_PARAMETER(uint32, LandSeed)
    SHADER_PARAMETER(float, LandRadiusM)
    SHADER_PARAMETER(float, LandWidthScale)
    SHADER_PARAMETER(float, LandReliefScale)
    SHADER_PARAMETER(float, LandShelfDepth)
    SHADER_PARAMETER(float, LandAbyssDepth)
    SHADER_PARAMETER(float, LandCoastHeight)
    SHADER_PARAMETER(float, LandInteriorHeight)
END_SHADER_PARAMETER_STRUCT()

namespace VoxelLandGPU
{
    /** Render thread. The land parameters of Density: its bake's buffers (uploaded the first
     *  time any pass asks), or one-element stand-ins and LandMode 0 for the noise surface. */
    FVoxelLandShaderParameters GetParameters(FRDGBuilder& GraphBuilder, const FVoxelDensityGPUData& Density);

    /** Render thread. The debug views' parameters for Mode (VOXEL_LAND_VIEW_*, 0 none) and the
     *  sea radius (cm; 0: the density's sea level). The bake's attributes and plates are
     *  uploaded the first time a view needs them and kept with the bake; otherwise, or on the
     *  noise surface, one-element stand-ins. */
    FVoxelLandDebugParameters GetDebugParameters(FRDGBuilder& GraphBuilder, const FVoxelDensityGPUData& Density, int32 Mode, double SeaRadius);

    /** Render thread. The caves' parameters of Density: its constants and its cave bake
     *  (uploaded the first time any pass asks and kept with it), or CaveOn 0 and a one-element
     *  stand-in when it has no caves (the noise surface, caves off, no cave bake). */
    FVoxelCaveShaderParameters GetCaveParameters(FRDGBuilder& GraphBuilder, const FVoxelDensityGPUData& Density);
}
