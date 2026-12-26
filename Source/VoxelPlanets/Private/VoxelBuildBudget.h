#pragma once

#include "CoreMinimal.h"
#include "Templates/SharedPointer.h"

class FRHICommandListImmediate;

/**
 * Stage P1m (Unified Universe D-310): a background build's GPU time a frame, held to a budget.
 *
 * A planet built while play goes on (Unified Universe's planets ahead of the camera, in flight; the
 * bakes it prepares ahead of them) shares the GPU with the frame. The bake's plate pass and erosion
 * solve were sized for a build the player waits on: a 6 x 1024^2 bake in a handful of heavy frames,
 * 150-220 ms each on the owner's laptop (log of 2026-12-02). A budgeted build's commands are
 * bracketed by GPU timestamps (as the ocean's W8f), read back a few frames later without waiting,
 * and two things follow:
 *  - its scale: the share of its per-frame work counts (the solve's steps and loop iterations) that
 *    fits voxel.Planet.BuildGpuMs, learned from the frames that ran at a known scale and kept
 *    between builds;
 *  - its debt: a unit of work that can't be cut smaller (one solve step, one plate chunk) and costs
 *    more than the budget is paid back by frames that dispatch nothing, so the mean holds the budget.
 * A foreground build (the player waits on it: the home start) has neither.
 *
 * Without timestamps (none come back), a fixed scale and no debt.
 */
namespace VoxelBuildBudget
{
    struct FSpan;

    /** voxel.Planet.BuildGpuMs > 0. */
    bool IsOn();

    /** Any thread: the multiplier on a budgeted build's per-frame work counts (1/1024..1). */
    float Scale();

    /** Game thread, once a frame before a budgeted build dispatches: false while an overspend is
     *  being paid back (dispatch nothing this frame). Each frame's first call pays the frame's budget
     *  off the debt. */
    bool CanDispatch();

    /** Render thread: brackets a budgeted build's commands (the graphs executed between its
     *  construction and destruction). Nothing when bBudgeted is false or the budget is off. */
    class FScope
    {
    public:
        FScope(FRHICommandListImmediate& InRHICmdList, bool bInBudgeted);
        ~FScope();
        /** The commands inside ran per-frame work counts at this scale (Scale() when recorded):
         *  the frame teaches the scale. Unmarked spans only add their overspend to the debt. */
        void MarkScaled(float InScale);

    private:
        FRHICommandListImmediate& RHICmdList;
        TSharedPtr<FSpan> Span;
    };

    /** Game thread, for logs: the budget, the scale, and the budgeted frames' mean and peak since the
     *  last call (which resets them). */
    FString Describe();
}
