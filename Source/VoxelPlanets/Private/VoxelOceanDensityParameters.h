// VoxelOceanDensityParameters.h - The density's inputs as the ocean's shaders take them
// (VoxelOceanTerrainDepth.ush): the terrain's density (VoxelDensitySample.ush), the edits
// (VoxelEditSample.ush), the land's parameters, the shore field's inland-basin cull (stage O8) and
// the land surface cache (stage O9m). Filled by VoxelOceanPagesDetail::FillDensity
// (VoxelOceanPages.cpp); the pages' writes, the probe, the clipmap's static layer, the far sphere
// and (stage WM3) the own pass's surface (its lakes, VoxelOceanSurfacePass.usf) take it.

#pragma once

#include "CoreMinimal.h"
#include "RenderGraphResources.h"
#include "ShaderParameterMacros.h"
#include "VoxelLandGPU.h"

// The density (VoxelDensitySample.ush) and the edits (VoxelEditSample.ush), as the terrain's
// FVoxelDensityCS takes them, and the shore field's inland-basin cull (stage O8): what a page's
// vertices and the depth probe sample alike.
BEGIN_SHADER_PARAMETER_STRUCT(FVoxelOceanDensityParameters, )
    SHADER_PARAMETER_RDG_BUFFER_SRV(StructuredBuffer<FVoxelOctave>, Octaves)
    SHADER_PARAMETER_RDG_BUFFER_SRV(StructuredBuffer<uint>, EditCells)
    SHADER_PARAMETER_RDG_BUFFER_SRV(StructuredBuffer<uint>, EditOpList)
    SHADER_PARAMETER_RDG_BUFFER_SRV(StructuredBuffer<uint>, EditOps)
    SHADER_PARAMETER(uint32, EditTableMask)
    SHADER_PARAMETER(uint32, EditCellShift)
    SHADER_PARAMETER(uint32, EditOpCount)
    SHADER_PARAMETER(FVector2f, HalfFinest)
    SHADER_PARAMETER(uint32, ContinentOctaves)
    SHADER_PARAMETER(uint32, MountainOctaves)
    SHADER_PARAMETER(uint32, DetailOctaves)
    SHADER_PARAMETER(FVector2f, InvNormContinent)
    SHADER_PARAMETER(FVector2f, InvNormMountain)
    SHADER_PARAMETER(FVector2f, InvNormDetail)
    SHADER_PARAMETER(FVector2f, PlanetRadius)
    SHADER_PARAMETER(FVector2f, NoiseAmplitude)
    SHADER_PARAMETER(FVector2f, ContinentWeight)
    SHADER_PARAMETER(FVector2f, MountainWeight)
    SHADER_PARAMETER(FVector2f, MountainStart)
    SHADER_PARAMETER(FVector2f, MountainBlend)
    SHADER_PARAMETER(FVector2f, DetailWeight)
    SHADER_PARAMETER(float, RidgeGain)
    SHADER_PARAMETER(float, SlopeDamping)
    SHADER_PARAMETER_STRUCT_INCLUDE(FVoxelLandShaderParameters, Land)
    SHADER_PARAMETER_TEXTURE(Texture2DArray, ShoreTexture)
    SHADER_PARAMETER(uint32, ShoreN)
    SHADER_PARAMETER(float, ShoreReach)
    SHADER_PARAMETER(float, ShoreMarginM)
    SHADER_PARAMETER(float, DepthFootprint)
    SHADER_PARAMETER(FVector2f, SeaRadius)
    // Stage WM3: the land's lake levels per cell bound (VoxelOceanTerrainDepth.ush, OceanLakeLevels).
    SHADER_PARAMETER(uint32, OceanLakeLevels)
    // The land surface cache (stage O9m; VoxelOceanTerrainDepth.ush).
    SHADER_PARAMETER_TEXTURE(Texture2D, LandCacheHeight)
    SHADER_PARAMETER_TEXTURE(Texture2D, LandCacheSlope)
    SHADER_PARAMETER_TEXTURE(Texture2D, LandCacheFields)
    SHADER_PARAMETER_TEXTURE(Texture2D, LandCacheState)
    SHADER_PARAMETER(uint32, LandCacheOn)
    SHADER_PARAMETER(FVector2f, LandCacheSeaRadius)
    SHADER_PARAMETER(float, LandCacheSeaOffset)
END_SHADER_PARAMETER_STRUCT()
