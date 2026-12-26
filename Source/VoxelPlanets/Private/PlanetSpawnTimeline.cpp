#include "PlanetSpawnTimeline.h"
#include "VoxelPlanets.h"
#include "CoreGlobals.h"
#include "HAL/IConsoleManager.h"
#include "HAL/PlatformTime.h"
#include "Misc/App.h"
#include "ProfilingDebugging/MiscTrace.h"
#include "DynamicRHI.h"   // Stage P1m: RHIGetGPUFrameCycles (the GPU's last frame, in the frame lines)

static TAutoConsoleVariable<float> CVarVoxelPlanetSpawnHitchMs(
    TEXT("voxel.Planet.SpawnHitchMs"), 50.0f,
    TEXT("Stage P1k. A planet build's frames longer than this (ms) are logged, one line each: the planet's, its ocean's and its terrain's ")
    TEXT("parts of the frame, its longest steps, and the rest (other actors, the render thread's wait, the editor). 0: none. Measurement only."),
    ECVF_Default);

FPlanetSpawnTimeline* FPlanetSpawnTimeline::CurrentTimeline = nullptr;

namespace PlanetSpawnTimelineDetail
{
    const TCHAR* MarkName(FPlanetSpawnTimeline::EMark What)
    {
        switch (What)
        {
        case FPlanetSpawnTimeline::EMark::Bake: return TEXT("bake");
        case FPlanetSpawnTimeline::EMark::Rivers: return TEXT("rivers");
        case FPlanetSpawnTimeline::EMark::Noise: return TEXT("noise pack");
        case FPlanetSpawnTimeline::EMark::ClimateStart: return TEXT("climate capture started");
        case FPlanetSpawnTimeline::EMark::Atmosphere: return TEXT("atmosphere on");
        case FPlanetSpawnTimeline::EMark::Climate: return TEXT("climate");
        case FPlanetSpawnTimeline::EMark::Initialize: return TEXT("initialized");
        case FPlanetSpawnTimeline::EMark::TerrainFirst: return TEXT("first terrain");
        case FPlanetSpawnTimeline::EMark::TerrainSettled: return TEXT("terrain settled");
        case FPlanetSpawnTimeline::EMark::Shore: return TEXT("shore field");
        case FPlanetSpawnTimeline::EMark::Coast: return TEXT("coast field");
        default: return TEXT("?");
        }
    }

    const TCHAR* PartName(FPlanetSpawnTimeline::EPart What)
    {
        switch (What)
        {
        case FPlanetSpawnTimeline::EPart::Planet: return TEXT("the planet");
        case FPlanetSpawnTimeline::EPart::Ocean: return TEXT("its ocean");
        case FPlanetSpawnTimeline::EPart::Terrain: return TEXT("its terrain");
        case FPlanetSpawnTimeline::EPart::TerrainMaterial: return TEXT("its land material");
        default: return TEXT("?");
        }
    }

    const TCHAR* SpentName(FPlanetSpawnTimeline::ESpent What)
    {
        switch (What)
        {
        case FPlanetSpawnTimeline::ESpent::BakeGate: return TEXT("bake gate");
        case FPlanetSpawnTimeline::ESpent::ClimateBase: return TEXT("climate base");
        case FPlanetSpawnTimeline::ESpent::AtmosphereConfig: return TEXT("atmosphere config");
        case FPlanetSpawnTimeline::ESpent::Field: return TEXT("climate field");
        case FPlanetSpawnTimeline::ESpent::Shelf: return TEXT("ice shelf");
        case FPlanetSpawnTimeline::ESpent::Compositor: return TEXT("compositor");
        case FPlanetSpawnTimeline::ESpent::Terrain: return TEXT("terrain init");
        case FPlanetSpawnTimeline::ESpent::Ocean: return TEXT("ocean init");
        case FPlanetSpawnTimeline::ESpent::Initialize: return TEXT("Initialize in all");
        default: return TEXT("?");
        }
    }
}

void FPlanetSpawnTimeline::Clear()
{
    StartSeconds = 0.0;
    for (double& V : At) V = -1.0;
    for (double& V : Spent) V = 0.0;
    Ticks = 0;
    LongestTick = 0.0;
    TickSum = 0.0;
    BakeSource = TEXT("");
    ClimateOutcome.Reset();
    NotedFrame = 0;
    for (double& V : PartSeconds) V = 0.0;
    Steps.Reset();
    LongFrames = 0;
    LongestFrame = 0.0;
}

void FPlanetSpawnTimeline::Begin(const FString& InPlanet, const TCHAR* InReason)
{
    if (IsRunning())
        End(TEXT("interrupted by another build"));
    Clear();
    Planet = InPlanet;
    Reason = InReason;
    StartSeconds = FPlatformTime::Seconds();
    TRACE_BOOKMARK(TEXT("Planet %s: build starts (%s)"), *Planet, Reason);
}

double FPlanetSpawnTimeline::Elapsed() const
{
    return IsRunning() ? FPlatformTime::Seconds() - StartSeconds : 0.0;
}

void FPlanetSpawnTimeline::Mark(EMark What)
{
    if (!IsRunning() || Has(What)) return;
    At[(int32)What] = FPlatformTime::Seconds() - StartSeconds;
    TRACE_BOOKMARK(TEXT("Planet %s: %s"), *Planet, PlanetSpawnTimelineDetail::MarkName(What));
}

void FPlanetSpawnTimeline::AddSpent(ESpent What, double Seconds)
{
    if (!IsRunning()) return;
    Spent[(int32)What] += Seconds;
    // (Stage P1k: a step of the frame too; Initialize holds the terrain's and the ocean's.)
    if (What != ESpent::Initialize)
        NoteStep(PlanetSpawnTimelineDetail::SpentName(What), Seconds);
}

FPlanetSpawnTimeline* FPlanetSpawnTimeline::Current()
{
    return IsInGameThread() ? CurrentTimeline : nullptr;
}

void FPlanetSpawnTimeline::RollFrame()
{
    using namespace PlanetSpawnTimelineDetail;
    const uint64 Frame = GFrameCounter;
    if (Frame == NotedFrame) return;
    // The noted frame is over. Its length: this frame's delta (the time from its start to this
    // one's), when this is the frame right after it.
    const float HitchMs = CVarVoxelPlanetSpawnHitchMs.GetValueOnGameThread();
    if (NotedFrame != 0 && Frame == NotedFrame + 1 && HitchMs > 0.0f)
    {
        const double FrameSeconds = FApp::GetDeltaTime();
        if (FrameSeconds * 1000.0 > HitchMs)
        {
            LongFrames++;
            LongestFrame = FMath::Max(LongestFrame, FrameSeconds);
            double Parts = 0.0;
            FString PartText;
            for (int32 i = 0; i < (int32)EPart::Num; i++)
            {
                Parts += PartSeconds[i];
                if (PartSeconds[i] < 0.0005) continue;
                PartText += FString::Printf(TEXT("%s%s %.0f"), PartText.IsEmpty() ? TEXT("") : TEXT(", "), PartName((EPart)i), PartSeconds[i] * 1000.0);
            }
            Steps.Sort([](const TPair<const TCHAR*, double>& A, const TPair<const TCHAR*, double>& B) { return A.Value > B.Value; });
            FString StepText;
            for (int32 i = 0; i < FMath::Min(Steps.Num(), 6); i++)
            {
                if (Steps[i].Value < 0.001) break;
                StepText += FString::Printf(TEXT("%s%s %.0f"), StepText.IsEmpty() ? TEXT("") : TEXT(", "), Steps[i].Key, Steps[i].Value * 1000.0);
            }
            // Stage P1m (D-310): the GPU's last whole frame (a frame or two behind this one): near
            // the frame's length, the GPU's work held it; far below it, the render thread did (a
            // pipeline state made on first use, a flush).
            const double GpuMs = FPlatformTime::ToMilliseconds(RHIGetGPUFrameCycles(0));
            UE_LOG(LogVoxelPlanets, Log, TEXT("[Planet] %s spawn frame at %.2f s: %.0f ms. Game thread ms: %s; the rest %.0f (other actors, the render thread's wait, the editor). The longest steps: %s. The GPU's last frame: %.0f ms."),
                *Planet, Elapsed(), FrameSeconds * 1000.0, PartText.IsEmpty() ? TEXT("none of the planet's") : *PartText,
                FMath::Max(FrameSeconds - Parts, 0.0) * 1000.0, StepText.IsEmpty() ? TEXT("none timed") : *StepText, GpuMs);
        }
    }
    NotedFrame = Frame;
    for (double& V : PartSeconds) V = 0.0;
    Steps.Reset();
}

void FPlanetSpawnTimeline::NotePart(EPart What, double Seconds)
{
    if (!IsRunning()) return;
    RollFrame();
    PartSeconds[(int32)What] += Seconds;
}

void FPlanetSpawnTimeline::NoteStep(const TCHAR* Name, double Seconds)
{
    if (!IsRunning() || !Name) return;
    RollFrame();
    for (TPair<const TCHAR*, double>& Step : Steps)
    {
        if (Step.Key == Name)
        {
            Step.Value += Seconds;
            return;
        }
    }
    Steps.Emplace(Name, Seconds);
}

FPlanetSpawnPart::FPlanetSpawnPart(FPlanetSpawnTimeline* InTimeline, FPlanetSpawnTimeline::EPart InWhat)
    : Timeline(InTimeline && InTimeline->IsRunning() && IsInGameThread() ? InTimeline : nullptr)
    , Previous(FPlanetSpawnTimeline::CurrentTimeline)
    , What(InWhat)
    , Start(FPlatformTime::Seconds())
{
    if (IsInGameThread())
        FPlanetSpawnTimeline::CurrentTimeline = Timeline;
    // (The frame rolls over before this part's steps note into it.)
    if (Timeline)
        Timeline->RollFrame();
}

FPlanetSpawnPart::~FPlanetSpawnPart()
{
    if (Timeline)
        Timeline->NotePart(What, FPlatformTime::Seconds() - Start);
    if (IsInGameThread())
        FPlanetSpawnTimeline::CurrentTimeline = Previous;
}

FPlanetSpawnStep::FPlanetSpawnStep(const TCHAR* InName)
    : Timeline(FPlanetSpawnTimeline::Current())
    , Name(InName)
    , Start(Timeline ? FPlatformTime::Seconds() : 0.0)
{
}

FPlanetSpawnStep::~FPlanetSpawnStep()
{
    if (Timeline)
        Timeline->NoteStep(Name, FPlatformTime::Seconds() - Start);
}

void FPlanetSpawnTimeline::NoteTick(double Seconds)
{
    if (!IsRunning()) return;
    Ticks++;
    TickSum += Seconds;
    LongestTick = FMath::Max(LongestTick, Seconds);
}

void FPlanetSpawnTimeline::End(const TCHAR* Why)
{
    using namespace PlanetSpawnTimelineDetail;
    if (!IsRunning()) return;
    FString Marks;
    for (int32 i = 0; i < (int32)EMark::Num; i++)
    {
        if (At[i] < 0.0) continue;
        Marks += FString::Printf(TEXT("%s%s %.2f"), Marks.IsEmpty() ? TEXT("") : TEXT(", "), MarkName((EMark)i), At[i]);
        if ((EMark)i == EMark::Bake && *BakeSource)
            Marks += FString::Printf(TEXT(" (%s)"), BakeSource);
        if ((EMark)i == EMark::Climate && !ClimateOutcome.IsEmpty())
            Marks += FString::Printf(TEXT(" (%s)"), *ClimateOutcome);
    }
    FString Times;
    for (int32 i = 0; i < (int32)ESpent::Num; i++)
    {
        if (Spent[i] <= 0.0) continue;
        Times += FString::Printf(TEXT("%s%s %.0f"), Times.IsEmpty() ? TEXT("") : TEXT(", "), SpentName((ESpent)i), Spent[i] * 1000.0);
    }
    UE_LOG(LogVoxelPlanets, Log, TEXT("[Planet] %s spawn timeline (%s%s%s), seconds from the start: %s. Game thread ms: %s; the planet's ticks %d, %.0f ms in all, the longest %.0f ms; frames over %.0f ms: %d, the longest %.0f ms."),
        *Planet, Reason, Why ? TEXT("; ") : TEXT(""), Why ? Why : TEXT(""), Marks.IsEmpty() ? TEXT("none") : *Marks,
        Times.IsEmpty() ? TEXT("none") : *Times, Ticks, TickSum * 1000.0, LongestTick * 1000.0,
        CVarVoxelPlanetSpawnHitchMs.GetValueOnGameThread(), LongFrames, LongestFrame * 1000.0);
    TRACE_BOOKMARK(TEXT("Planet %s: timeline ends"), *Planet);
    Clear();
}
