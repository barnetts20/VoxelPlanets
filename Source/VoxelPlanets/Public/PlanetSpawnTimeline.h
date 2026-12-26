// PlanetSpawnTimeline.h - Stage P1a: one planet build's timeline, for measuring the spawn.
//
// From the tick that starts a build (a spawn, a pool acquire at a new radius, a rebuild) until the
// terrain's first fill has settled (and the ocean's shore field is in): when each stage became
// ready, in seconds from the start, and the game thread's time in the synchronous steps. Logged
// once per build as one line ("[Planet] <name> spawn timeline ..."), each milestone marked in
// Unreal Insights as a bookmark. Measurement only: nothing reads it back.

#pragma once

#include "CoreMinimal.h"

struct VOXELPLANETS_API FPlanetSpawnTimeline
{
    /** Milestones, each recorded the first time it is reached. */
    enum class EMark : uint8
    {
        Bake,            // the land bake held for the key (loaded, solved or kept)
        Rivers,          // its rivers built
        Noise,           // the shared noise pack read
        ClimateStart,    // the climate capture began (the atmosphere configured, the sim restarted)
        Atmosphere,      // the atmosphere first configured and active (it draws from here)
        Climate,         // the climate gate passed (a snapshot, or the provisional model)
        Initialize,      // the planet's Initialize returned (terrain, ocean and atmosphere set up)
        TerrainFirst,    // the first terrain bricks on screen
        TerrainSettled,  // the first fill done: nothing left to mesh for the camera
        Shore,           // the ocean's shore field in
        Coast,           // the ocean's coastal field in
        Num
    };

    /** Game-thread time in the build's synchronous steps (summed over the build). */
    enum class ESpent : uint8
    {
        BakeGate,          // TickLandBake (the baker's ticks, the rivers' and the noise's checks)
        ClimateBase,       // VoxelLandClimate::BuildBase
        AtmosphereConfig,  // ConfigureAtmosphere (its surface map included)
        Field,             // RebuildLandClimateTarget (the job's launch and its result's apply: BuildMap + MakeField run on a worker, P1i)
        Shelf,             // UpdateIceShelf (the launch and the poll: MakeIceShelfBake runs on a worker, P1d)
        Compositor,        // PrebuildCompositor and BuildCompositor (the launch and the take: the density is made on a worker, P1i)
        Terrain,           // the terrain's InitializeFromOwner (its rebuild, the material)
        Ocean,             // ConfigureOcean (the ocean's initialization)
        Initialize,        // the whole Initialize
        Num
    };

    FPlanetSpawnTimeline() { Clear(); }

    bool IsRunning() const { return StartSeconds > 0.0; }
    bool Has(EMark What) const { return At[(int32)What] >= 0.0; }
    /** Seconds from the start to a milestone (negative before it). */
    double When(EMark What) const { return At[(int32)What]; }

    /** Starts a timeline (a running one is logged first, as interrupted). */
    void Begin(const FString& InPlanet, const TCHAR* InReason);
    /** Records a milestone the first time it is reached (and bookmarks it). */
    void Mark(EMark What);
    void AddSpent(ESpent What, double Seconds);
    /** The planet's tick time while the build runs (the longest is the spawn's worst hitch on
     *  the game thread from the planet itself). */
    void NoteTick(double Seconds);

    /** Stage P1k: THE BUILD'S LONG FRAMES. The planet's tick is one of several things a build
     *  spends a frame on: its ocean's tick and its terrain's (their first ticks set up their
     *  pages, rings and bricks), the terrain's land material at the end of the actors' tick.
     *  Each notes its part of the frame (FPlanetSpawnPart) and the steps inside it
     *  (FPlanetSpawnStep, and every ESpent). A frame of the build longer than
     *  voxel.Planet.SpawnHitchMs is logged as one line when the next frame's first note comes:
     *  its length, the parts, its longest steps, and the rest (other actors, the render thread's
     *  wait, the editor). Measurement only. */
    enum class EPart : uint8
    {
        Planet,           // APlanetActor::Tick
        Ocean,            // AOceanSphereActor::Tick
        Terrain,          // APlanetTerrainActor::Tick (the bricks)
        TerrainMaterial,  // APlanetTerrainActor::OnWorldPostActorTick (the land material and its cache)
        Num
    };
    void NotePart(EPart What, double Seconds);
    void NoteStep(const TCHAR* Name, double Seconds);

    /** The timeline of the build the game thread is in now (set by FPlanetSpawnPart while a
     *  build's planet, ocean or terrain ticks), for FPlanetSpawnStep anywhere under them. Null
     *  outside a build. Game thread only. */
    static FPlanetSpawnTimeline* Current();
    void SetBakeSource(const TCHAR* InSource) { BakeSource = InSource; }
    void SetClimateOutcome(const FString& InOutcome) { ClimateOutcome = InOutcome; }
    /** Seconds since the start (0 when not running). */
    double Elapsed() const;
    /** Logs the line and stops. */
    void End(const TCHAR* Why = nullptr);

private:
    FString Planet;
    const TCHAR* Reason = TEXT("");
    const TCHAR* BakeSource = TEXT("");
    FString ClimateOutcome;
    double StartSeconds = 0.0;
    double At[(int32)EMark::Num] = {};
    double Spent[(int32)ESpent::Num] = {};
    int32 Ticks = 0;
    double LongestTick = 0.0;
    double TickSum = 0.0;

    // Stage P1k: the frame being noted (GFrameCounter), its parts and steps, and the build's
    // long frames so far.
    uint64 NotedFrame = 0;
    double PartSeconds[(int32)EPart::Num] = {};
    TArray<TPair<const TCHAR*, double>, TInlineAllocator<24>> Steps;
    int32 LongFrames = 0;
    double LongestFrame = 0.0;
    /** Closes the noted frame when the game thread is past it (logged when it was long). */
    void RollFrame();

    friend struct FPlanetSpawnPart;
    static FPlanetSpawnTimeline* CurrentTimeline;

    void Clear();
};

/** Stage P1k: a part of a build's frame (the planet's, its ocean's or its terrain's tick): its
 *  time noted, and its timeline current for the steps under it. A null timeline (no build
 *  running) makes none current. */
struct VOXELPLANETS_API FPlanetSpawnPart
{
    FPlanetSpawnPart(FPlanetSpawnTimeline* InTimeline, FPlanetSpawnTimeline::EPart InWhat);
    ~FPlanetSpawnPart();

    FPlanetSpawnPart(const FPlanetSpawnPart&) = delete;
    FPlanetSpawnPart& operator=(const FPlanetSpawnPart&) = delete;

private:
    FPlanetSpawnTimeline* Timeline;
    FPlanetSpawnTimeline* Previous;
    FPlanetSpawnTimeline::EPart What;
    double Start;
};

/** Stage P1k: a step's game-thread time, noted in the current build's timeline (none outside
 *  one). Name: a string literal (steps are summed by its address). */
struct VOXELPLANETS_API FPlanetSpawnStep
{
    explicit FPlanetSpawnStep(const TCHAR* InName);
    ~FPlanetSpawnStep();

    FPlanetSpawnStep(const FPlanetSpawnStep&) = delete;
    FPlanetSpawnStep& operator=(const FPlanetSpawnStep&) = delete;

private:
    FPlanetSpawnTimeline* Timeline;
    const TCHAR* Name;
    double Start;
};
