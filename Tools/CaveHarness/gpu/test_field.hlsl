// glslang test of the caves' field (Shaders/Private/VoxelLandCaves.ush): the GPU code's scratch.
// K1's gather crashed the GPU with ~10 KB of thread-local arrays a thread; the field must compile
// with none (no OpTypeArray in the SPIR-V). From Tools/CaveHarness/gpu:
//   glslangValidator -D -V -S comp -e TestCS test_field.hlsl -o field.spv && spirv-dis field.spv | grep -c OpTypeArray
#define VOXEL_FUNC
#define VOXEL_LAND_ARGS_DECL
#define VOXEL_LAND_ARGS
uint LandN;
uint LandPad;
#include "../../../Shaders/Private/VoxelCaveParameters.ush"
#include "../../../Shaders/Private/VoxelLandCaves.ush"
RWStructuredBuffer<float> OutDistance;
StructuredBuffer<float4> InSamples;
[numthreads(64, 1, 1)]
void TestCS(uint3 Id : SV_DispatchThreadID)
{
    const float4 A = InSamples[Id.x * 3u];
    const float4 B = InSamples[Id.x * 3u + 1u];
    const float4 C = InSamples[Id.x * 3u + 2u];
    FVoxelCaveSample S;
    S.Face = asuint(A.x);
    S.IU = asint(A.y);
    S.IV = asint(A.z);
    S.FU = A.w;
    S.FV = B.x;
    S.Z = B.y;
    S.EU = float3(B.z, B.w, C.x);
    S.EV = float3(C.y, C.z, 0.0f);
    S.Up = float3(0.0f, 0.0f, 1.0f);
    S.Land = C.w;
    S.Bake = C.w;
    S.Province = 0.0f;
    S.Footprint = 1.0f;
    OutDistance[Id.x] = VoxelCaveDistance(S).Distance;
}
