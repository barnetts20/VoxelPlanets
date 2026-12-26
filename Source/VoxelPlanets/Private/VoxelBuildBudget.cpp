#include "VoxelBuildBudget.h"
#include "VoxelPlanets.h"
#include "CoreGlobals.h"
#include "HAL/IConsoleManager.h"
#include "Misc/ScopeLock.h"
#include "DynamicRHI.h"
#include "RHI.h"
#include "RHICommandList.h"
#include "RenderingThread.h"
#include <atomic>

static TAutoConsoleVariable<float> CVarVoxelPlanetBuildGpuMs(
    TEXT("voxel.Planet.BuildGpuMs"), 4.0f,
    TEXT("Stage P1m: GPU ms a frame a planet built in the background may take (APlanetActor::SetBuildInBackground: Unified Universe's planets ahead of the camera, and the bakes it prepares ahead of them): the bake's plate pass and its erosion solve are sized to it by GPU timestamps, and a step that can't be cut smaller is paid back by frames without one. A foreground build (the player waits on it) is never budgeted. 0: no budget (background builds run as fast as the GPU goes, as before)."),
    ECVF_Default);

namespace VoxelBuildBudget
{
    struct FSpan
    {
        uint32 Frame = 0;
        bool bScaled = false;
        float Scale = 1.0f;
        FRenderQueryRHIRef BeginQuery;
        FRenderQueryRHIRef EndQuery;
    };
}

namespace VoxelBuildBudgetDetail
{
    using namespace VoxelBuildBudget;

    /** Frames a span waits before it's read (its commands have run by then). */
    constexpr uint32 ReadAfterFrames = 2;
    /** A span not resolved by then is dropped (a device lost, a query never run). */
    constexpr uint32 DropAfterFrames = 120;
    /** A frame resolved later than this teaches nothing (a build long gone). */
    constexpr uint32 StaleFrames = 30;
    constexpr float MinScale = 1.0f / 1024.0f;
    /** The first background build's scale, before any frame has been measured (a sixteenth of the
     *  foreground's work a frame). */
    constexpr float StartScale = 1.0f / 16.0f;
    /** Without timestamps: a fixed share. */
    constexpr float FallbackScale = 1.0f / 8.0f;
    constexpr float MaxDebtMs = 1000.0f;
    /** Dropped spans, with none ever read, that mean the GPU gives no timestamps. */
    constexpr int32 GiveUpDrops = 16;

    struct FFrameSum
    {
        float Ms = 0.0f;
        bool bScaled = false;
        float Scale = 1.0f;
    };

    // Behind Lock: the spans and sums (render thread), the debt (both threads), the log's figures.
    // Never destructed: nothing of the RHI's is released after the RHI at exit.
    struct FState
    {
        FCriticalSection Lock;
        TArray<TSharedPtr<FSpan>> Pending;
        TArray<FRenderQueryRHIRef> Free;
        TMap<uint32, FFrameSum> Sums;
        float DebtMs = 0.0f;
        uint64 PaidFrame = 0;
        int32 Reads = 0;
        int32 Drops = 0;
        int32 StatFrames = 0;
        float StatMs = 0.0f;
        float StatPeak = 0.0f;
    };

    static FState& State()
    {
        static FState* S = new FState();
        return *S;
    }

    static std::atomic<float> GScale{ StartScale };
    static std::atomic<bool> GNoTimestamps{ false };

    static float TargetMs()
    {
        return FMath::Max(CVarVoxelPlanetBuildGpuMs.GetValueOnAnyThread(), 0.0f);
    }

    static FRenderQueryRHIRef Allocate(FState& S)
    {
        if (S.Free.Num() > 0) return S.Free.Pop(EAllowShrinking::No);
        return RHICreateRenderQuery(RQT_AbsoluteTime);
    }

    /** A whole frame's budgeted GPU time: its overspend to the debt; a frame that ran at a known
     *  scale sets the scale for the next (from what it cost at that scale, so the readback's lag
     *  doesn't compound: each frame answers for its own). */
    static void OnFrame(FState& S, const FFrameSum& Sum)
    {
        const float Target = TargetMs();
        if (Target <= 0.0f || Sum.Ms <= 0.0f) return;
        S.StatFrames++;
        S.StatMs += Sum.Ms;
        S.StatPeak = FMath::Max(S.StatPeak, Sum.Ms);
        if (Sum.Ms > Target)
            S.DebtMs = FMath::Min(S.DebtMs + (Sum.Ms - Target), MaxDebtMs);
        if (!Sum.bScaled) return;
        // 0.9: aim a little under the budget. Growth at most x1.25 a frame (a frame that did little
        // says little about a frame that does more).
        const float Ratio = 0.9f * Target / FMath::Max(Sum.Ms, 0.01f);
        const float Next = Sum.Scale * FMath::Min(Ratio, 1.25f);
        GScale.store(FMath::Clamp(Next, MinScale, 1.0f), std::memory_order_relaxed);
    }

    /** Render thread, behind the lock: the spans that have come back, summed into their frames;
     *  the frames no span can join any more applied, oldest first. */
    static void Poll(FState& S)
    {
        const uint32 Now = GFrameNumberRenderThread;
        for (int32 i = S.Pending.Num() - 1; i >= 0; i--)
        {
            FSpan& Span = *S.Pending[i];
            if (Now < Span.Frame + ReadAfterFrames) continue;
            uint64 BeginUs = 0, EndUs = 0;
            const bool bBegin = RHIGetRenderQueryResult(Span.BeginQuery.GetReference(), BeginUs, false);
            const bool bEnd = bBegin && RHIGetRenderQueryResult(Span.EndQuery.GetReference(), EndUs, false);
            if (!bEnd)
            {
                if (Now > Span.Frame + DropAfterFrames)
                {
                    if (S.Reads == 0 && ++S.Drops >= GiveUpDrops)
                    {
                        GNoTimestamps.store(true);
                        GScale.store(FallbackScale);
                        UE_LOG(LogVoxelPlanets, Warning, TEXT("[Planet] The build budget's GPU timestamps never came back; background builds run at a fixed %.3f of their work a frame (voxel.Planet.BuildGpuMs can't hold)."), FallbackScale);
                    }
                    S.Pending.RemoveAtSwap(i, EAllowShrinking::No);
                }
                continue;
            }
            S.Reads++;
            FFrameSum& Sum = S.Sums.FindOrAdd(Span.Frame);
            // RQT_AbsoluteTime reads in microseconds.
            Sum.Ms += EndUs > BeginUs ? (float)((double)(EndUs - BeginUs) * 0.001) : 0.0f;
            if (Span.bScaled)
            {
                Sum.Scale = Sum.bScaled ? FMath::Min(Sum.Scale, Span.Scale) : Span.Scale;
                Sum.bScaled = true;
            }
            S.Free.Add(MoveTemp(Span.BeginQuery));
            S.Free.Add(MoveTemp(Span.EndQuery));
            S.Pending.RemoveAtSwap(i, EAllowShrinking::No);
        }
        TArray<uint32> Ready;
        for (const TPair<uint32, FFrameSum>& It : S.Sums)
        {
            if (Now < It.Key + ReadAfterFrames + 1) continue;
            bool bWaiting = false;
            for (const TSharedPtr<FSpan>& P : S.Pending)
                if (P->Frame == It.Key) { bWaiting = true; break; }
            if (!bWaiting) Ready.Add(It.Key);
        }
        Ready.Sort();
        for (uint32 F : Ready)
        {
            const FFrameSum Sum = S.Sums.FindAndRemoveChecked(F);
            if (Now <= F + StaleFrames)
                OnFrame(S, Sum);
        }
    }
}

namespace VoxelBuildBudget
{
    bool IsOn()
    {
        return VoxelBuildBudgetDetail::TargetMs() > 0.0f;
    }

    float Scale()
    {
        return IsOn() ? VoxelBuildBudgetDetail::GScale.load(std::memory_order_relaxed) : 1.0f;
    }

    bool CanDispatch()
    {
        using namespace VoxelBuildBudgetDetail;
        if (!IsOn() || GNoTimestamps.load(std::memory_order_relaxed)) return true;
        FState& S = State();
        FScopeLock Lock(&S.Lock);
        if (S.PaidFrame != GFrameCounter)
        {
            S.PaidFrame = GFrameCounter;
            S.DebtMs = FMath::Max(0.0f, S.DebtMs - TargetMs());
        }
        return S.DebtMs <= 0.0f;
    }

    FScope::FScope(FRHICommandListImmediate& InRHICmdList, bool bInBudgeted)
        : RHICmdList(InRHICmdList)
    {
        using namespace VoxelBuildBudgetDetail;
        if (!bInBudgeted || !IsOn() || GNoTimestamps.load(std::memory_order_relaxed)) return;
        FState& S = State();
        FScopeLock Lock(&S.Lock);
        Poll(S);
        TSharedPtr<FSpan> New = MakeShared<FSpan>();
        New->Frame = GFrameNumberRenderThread;
        New->BeginQuery = Allocate(S);
        if (!New->BeginQuery.IsValid()) return;
        RHICmdList.EndRenderQuery(New->BeginQuery);
        Span = MoveTemp(New);
    }

    FScope::~FScope()
    {
        using namespace VoxelBuildBudgetDetail;
        if (!Span.IsValid()) return;
        FState& S = State();
        FScopeLock Lock(&S.Lock);
        FRenderQueryRHIRef Query = Allocate(S);
        if (!Query.IsValid()) return;
        RHICmdList.EndRenderQuery(Query);
        Span->EndQuery = MoveTemp(Query);
        S.Pending.Add(Span);
    }

    void FScope::MarkScaled(float InScale)
    {
        if (!Span.IsValid()) return;
        Span->bScaled = true;
        Span->Scale = InScale;
    }

    FString Describe()
    {
        using namespace VoxelBuildBudgetDetail;
        if (!IsOn()) return TEXT("no build budget (voxel.Planet.BuildGpuMs 0)");
        if (GNoTimestamps.load()) return FString::Printf(TEXT("build budget without timestamps: a fixed %.3f of the work a frame"), FallbackScale);
        FState& S = State();
        FScopeLock Lock(&S.Lock);
        const FString Out = FString::Printf(TEXT("build budget %.1f ms: scale %.4f; %d budgeted frames, mean %.1f ms, peak %.1f ms; debt %.1f ms"),
            TargetMs(), GScale.load(), S.StatFrames, S.StatFrames > 0 ? S.StatMs / (float)S.StatFrames : 0.0f, S.StatPeak, S.DebtMs);
        S.StatFrames = 0;
        S.StatMs = 0.0f;
        S.StatPeak = 0.0f;
        return Out;
    }
}
