// voxel.Caves.Entrances: finds the cave entrances (ramps and sinkholes) around the camera on every
// terrestrial planet (FVoxelTerrestrialDensity::FindCaveEntrances), logs the nearest and marks them
// with beacons (debug lines and spheres) for a while. A finding aid: the entrances are small next
// to a planet, and open in the mesh only near the camera (the caves close at coarse levels).

#include "AdaptiveVoxelActor.h"
#include "FDensitySampleCompositor.h"
#include "VoxelTerrestrialDensity.h"
#include "VoxelPlanets.h"
#include "EngineUtils.h"
#include "Engine/World.h"
#include "DrawDebugHelpers.h"
#include "HAL/IConsoleManager.h"
#include "HAL/PlatformTime.h"

namespace VoxelCaveDebug
{
    void Run(const TArray<FString>& Args, UWorld* World)
    {
        if (!World) return;
        const double RadiusKm = Args.Num() > 0 ? FMath::Clamp(FCString::Atod(*Args[0]), 0.2, 30.0) : 5.0;
        const float Seconds = Args.Num() > 1 ? FMath::Clamp(FCString::Atof(*Args[1]), 1.0f, 3600.0f) : 60.0f;
        int32 Planets = 0;
        for (TActorIterator<AAdaptiveVoxelActor> It(World); It; ++It)
        {
            const TSharedPtr<FDensitySampleCompositor> Compositor = It->GetDensityCompositor();
            if (!Compositor.IsValid()) continue;
            const TSharedPtr<const FVoxelTerrestrialDensity> Density = FVoxelTerrestrialDensity::Of(*Compositor);
            if (!Density.IsValid()) continue;
            Planets++;
            if (Density->GetCaveConstants().CaveOn == 0u)
            {
                UE_LOG(LogVoxelPlanets, Log, TEXT("[VoxelCaves] %s: the caves are off."), *It->GetName());
                continue;
            }
            // The camera in the terrain's frame (position and rotation only: the terrain is built at
            // world scale; AAdaptiveVoxelActor's).
            const FVector Camera = It->GetCameraPositionLocal();
            const FTransform Frame(It->GetActorRotation(), It->GetActorLocation());
            const double Start = FPlatformTime::Seconds();
            TArray<FVoxelCaveEntrance> Found;
            Density->FindCaveEntrances(Camera, RadiusKm * 1000.0, Found);
            const double Ms = (FPlatformTime::Seconds() - Start) * 1000.0;
            int32 Open = 0;
            for (const FVoxelCaveEntrance& E : Found)
            {
                Open += E.bOpen ? 1 : 0;
                const FVector Up = Frame.TransformVectorNoScale(E.Mouth.GetSafeNormal());
                const FVector Base = Frame.TransformPosition(E.Mouth);
                const FColor Colour = !E.bOpen ? FColor(255, 150, 0) : (E.bRamp ? FColor(0, 220, 255) : FColor(60, 255, 60));
                // A 500 m beacon and a 25 m sphere at the mouth.
                DrawDebugLine(World, Base, Base + Up * 50000.0, Colour, false, Seconds, 0, 300.0f);
                DrawDebugSphere(World, Base, 2500.0f, 12, Colour, false, Seconds, 0, 60.0f);
            }
            UE_LOG(LogVoxelPlanets, Log, TEXT("[VoxelCaves] %s: %d entrances within %.1f km of the camera, %d open at the land (beacons for %.0f s: green sinkholes, cyan ramps, orange ones that don't open); %.0f ms. Mouths in valley walls and sea caves aren't listed."),
                *It->GetName(), Found.Num(), RadiusKm, Open, Seconds, Ms);
            for (int32 i = 0; i < FMath::Min(Found.Num(), 12); i++)
            {
                const FVoxelCaveEntrance& E = Found[i];
                const FVector W = Frame.TransformPosition(E.Mouth);
                UE_LOG(LogVoxelPlanets, Log, TEXT("[VoxelCaves]   %s %.2f km, %s, %.0f m of rock over its passage; at world (%.0f, %.0f, %.0f)"),
                    E.bRamp ? TEXT("ramp    ") : TEXT("sinkhole"), E.DistanceM * 0.001, E.bOpen ? TEXT("open") : TEXT("doesn't open"), E.RockM, W.X, W.Y, W.Z);
            }
        }
        if (Planets == 0)
            UE_LOG(LogVoxelPlanets, Warning, TEXT("[VoxelCaves] No terrestrial planet with a density in this world."));
    }

    FAutoConsoleCommandWithWorldAndArgs Command(
        TEXT("voxel.Caves.Entrances"),
        TEXT("[radius km, 5] [seconds, 60] Finds the cave entrances (ramps and sinkholes) around the camera, logs the nearest and marks them with 500 m beacons: green sinkholes, cyan ramps, orange ones that don't open at the land. Mouths in valley walls and sea caves aren't listed."),
        FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&Run));
}
