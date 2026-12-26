// voxel.Land.WaterMap: the coarse water map (WM1, Design/WaterMap.md section 1;
// FVoxelTerrestrialDensity::WaterMapAt) around the camera on every terrestrial planet. Logs what
// the map says at the camera beside what GetWaterAt finds there today, and marks a grid of points
// around it for a while: at the body's level where the map has its water (the sea blue, a lake
// cyan) and on the land within a cell of a body (yellow), so the map's bodies can be compared
// with the drawn terrain and water before the shaping (WM2) and the ocean (WM3) read it. The
// points are depth tested: those under the terrain don't show.

#include "AdaptiveVoxelActor.h"
#include "FDensitySampleCompositor.h"
#include "VoxelTerrestrialDensity.h"
#include "VoxelLandBake.h"
#include "VoxelDensity.h"
#include "VoxelPlanets.h"
#include "EngineUtils.h"
#include "Engine/World.h"
#include "DrawDebugHelpers.h"
#include "HAL/IConsoleManager.h"
#include "HAL/PlatformTime.h"

namespace VoxelLandWaterMapDebug
{
    const TCHAR* BodyName(uint32 Body)
    {
        return Body == 0u ? TEXT("none") : (Body == 1u ? TEXT("the sea") : TEXT("a lake"));
    }

    const TCHAR* KindName(EVoxelWaterKind Kind)
    {
        switch (Kind)
        {
        case EVoxelWaterKind::Sea: return TEXT("sea");
        case EVoxelWaterKind::Lake: return TEXT("lake");
        case EVoxelWaterKind::River: return TEXT("river");
        default: return TEXT("none");
        }
    }

    void Run(const TArray<FString>& Args, UWorld* World)
    {
        if (!World) return;
        const double RadiusKm = Args.Num() > 0 ? FMath::Clamp(FCString::Atod(*Args[0]), 0.5, 200.0) : 20.0;
        const float Seconds = Args.Num() > 1 ? FMath::Clamp(FCString::Atof(*Args[1]), 1.0f, 3600.0f) : 60.0f;
        const int32 Half = Args.Num() > 2 ? FMath::Clamp(FCString::Atoi(*Args[2]), 8, 200) : 48;
        int32 Planets = 0;
        for (TActorIterator<AAdaptiveVoxelActor> It(World); It; ++It)
        {
            const TSharedPtr<FDensitySampleCompositor> Compositor = It->GetDensityCompositor();
            if (!Compositor.IsValid()) continue;
            const TSharedPtr<const FVoxelTerrestrialDensity> Density = FVoxelTerrestrialDensity::Of(*Compositor);
            if (!Density.IsValid()) continue;
            Planets++;
            const FVoxelLandBake& Bake = *Density->GetLandBake();
            if (Bake.WaterMap.Num() != Bake.NumCells())
            {
                UE_LOG(LogVoxelPlanets, Log, TEXT("[VoxelLand] %s: its bake has no water map."), *It->GetName());
                continue;
            }
            // The camera in the terrain's frame (AAdaptiveVoxelActor's: position and rotation only).
            const FVector Camera = It->GetCameraPositionLocal();
            if (Camera.IsNearlyZero()) continue;
            const FTransform Frame(It->GetActorRotation(), It->GetActorLocation());
            const double SeaRadius = Bake.SeaRadius;
            const double CellM = 0.5 * UE_DOUBLE_PI * SeaRadius * 0.01 / FMath::Max(Bake.N, 1);
            const double Start = FPlatformTime::Seconds();

            // At the camera: the map, and today's water (GetWaterAt's: the lake weight and the ground).
            const FVoxelLandWaterMapSample Here = Density->WaterMapAt(Camera);
            const FVoxelWaterSample Today = Density->WaterAt(Camera);
            UE_LOG(LogVoxelPlanets, Log, TEXT("[VoxelLand] %s water map at the camera: %s (body %u), level %.1f m, %.0f m %s its cell boundary (%.0f m into its cells), weight %.2f; today's water there: %s, surface %.1f m over ground %.1f m."),
                *It->GetName(), BodyName(Here.Body), Here.Body, Here.Level, FMath::Abs(Here.Distance), Here.Distance >= 0.0f ? TEXT("inside") : TEXT("outside"),
                Here.Inside, Here.Weight, KindName(Today.Kind), Today.SurfaceHeight, Today.GroundHeight);
            // Stage WM3: what the debug views' lake colour reads there: the bake's own lake level in
            // the warped point's cell (and whether the lakes are carved), and the bake's key.
            {
                int32 Cell = -1;
                bool bCarved = false;
                const float Level = Density->BakeLakeLevelAt(Camera, Cell, bCarved);
                const bool bSeaBit = Cell >= 0 && Bake.Attr.IsValidIndex(Cell) && (Bake.Attr[Cell] & FVoxelLandBake::SeaBit) != 0;
                const float Ground = Cell >= 0 && Bake.Height.IsValidIndex(Cell) ? Bake.Height[Cell] : 0.0f;
                UE_LOG(LogVoxelPlanets, Log, TEXT("[VoxelLand] %s bake %08x at the camera: cell %d, its lake level %s, its height %.1f m, sea bit %d; lakes carved %d; the map's body there %u."),
                    *It->GetName(), Bake.Key, Cell, Level > -1.0e30f ? *FString::Printf(TEXT("%.1f m"), Level) : TEXT("none"), Ground, bSeaBit ? 1 : 0,
                    bCarved ? 1 : 0, Cell >= 0 && Bake.WaterMap.IsValidIndex(Cell) ? (Bake.WaterMap[Cell] & 0xffffu) : 0u);
            }

            // The grid: (2 Half + 1)^2 points over the radius, in the tangent plane at the camera's
            // direction, each pushed to the sphere at its body's level.
            const FVector Up = Camera.GetSafeNormal();
            const FVector E1 = FVector::CrossProduct(FMath::Abs(Up.Z) < 0.9 ? FVector::UpVector : FVector::ForwardVector, Up).GetSafeNormal();
            const FVector E2 = FVector::CrossProduct(Up, E1);
            const double Step = RadiusKm * 1000.0 * 100.0 / (double)Half;   // cm
            int32 Water = 0;
            int32 Near = 0;
            for (int32 j = -Half; j <= Half; j++)
            {
                for (int32 i = -Half; i <= Half; i++)
                {
                    const FVector Dir = (Up * SeaRadius + E1 * (Step * i) + E2 * (Step * j)).GetSafeNormal();
                    const FVoxelLandWaterMapSample S = Density->WaterMapAt(Dir);
                    if (S.Body == 0u) continue;
                    FColor Colour = FColor::White;
                    if (S.Distance > 0.0f)
                    {
                        Colour = S.Body == 1u ? FColor(40, 110, 255) : FColor(0, 235, 235);
                        Water++;
                    }
                    else if (S.Distance > -CellM)
                    {
                        Colour = FColor(255, 210, 0);
                        Near++;
                    }
                    else
                    {
                        continue;
                    }
                    const FVector Local = Dir * (SeaRadius + (double)S.Level * 100.0 + 100.0);
                    DrawDebugPoint(World, Frame.TransformPosition(Local), 6.0f, Colour, false, Seconds, 0);
                }
            }
            UE_LOG(LogVoxelPlanets, Log, TEXT("[VoxelLand] %s water map within %.1f km of the camera: %d points with a body's water (blue the sea, cyan lakes, at the body's level), %d on the land within a cell of a body (yellow); points for %.0f s; %.0f ms. Cells %.0f m."),
                *It->GetName(), RadiusKm, Water, Near, Seconds, (FPlatformTime::Seconds() - Start) * 1000.0, CellM);
        }
        if (Planets == 0)
            UE_LOG(LogVoxelPlanets, Warning, TEXT("[VoxelLand] No terrestrial planet with a density in this world."));
    }

    FAutoConsoleCommandWithWorldAndArgs Command(
        TEXT("voxel.Land.WaterMap"),
        TEXT("[radius km, 20] [seconds, 60] [half grid, 48] WM1: logs the coarse water map at the camera beside today's water there, and marks a grid of points around it at the map's bodies' levels: blue the sea's water, cyan a lake's, yellow land within a cell of a body. Depth tested."),
        FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&Run));
}
