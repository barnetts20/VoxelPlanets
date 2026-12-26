// VoxelLandWaterMap.h - The coarse water map's build (Design/WaterMap.md section 1; stage WM1):
// per land bake cell, its body of water (none, the sea, a kept lake), and the signed distance to
// that body's cell boundary. VoxelLandWaterMap.ush has the layout, the bodies and the sampling.
// Plain C++ (no engine types): FVoxelLandBake::BuildWaterMap runs it on every bake path (GPU, CPU,
// cache, the climate's shelf), and the water harness checks the same code
// (Tools/LandWaterHarness/watermap_check.cpp).
//
// THE BODIES. Interior cells: the sea where the sea-connected bit is set (it already holds the
// lagoons at the sea's level, VoxelLandSea::Mark); else a lake's where the cell has a kept lake's
// level, the lake found by its cells joined 4-connected at one level (VoxelLandSea::FloodLakes'
// rule) and named by the kept lake whose id cell (FVoxelLandLake::Cell) lies among them; else land.
//
// THE DISTANCES, by propagating nearest boundary points (a Dijkstra over the interior cells,
// the cells within two 4-connected steps of each other, across the faces' edges, each cell keeping
// the boundary point nearest its centre among those its neighbours carry: within a few hundredths
// of a cell of the exact Euclidean distance, Tools/LandWaterHarness/watermap_check.cpp):
// - inside a body, from the boundary points of its cells (the midpoint of each body cell's centre
//   and a neighbour's of another body), through the body's own cells;
// - outside, from the same points on the land side (land cells next to a body), through land
//   cells; a land cell takes the body of the point it ends with.
// Both stop at the reach (VOXEL_LAND_WATER_MAP_REACH_CELLS face-centre cells); the arcs are on the
// unit sphere, stored in cells, so the map doesn't depend on the radius.
//
// THE APRONS take the cell of the interior cell holding their centres (VoxelLandSea::Mark's rule);
// the sampler reads one cell past an edge on the next face itself (VoxelLandWaterMapCellIndex).

#pragma once

#include "VoxelLandSea.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <queue>
#include <unordered_map>
#include <utility>
#include <vector>

namespace VoxelLandWaterMap
{
    constexpr int ReachCells = 4;              // VOXEL_LAND_WATER_MAP_REACH_CELLS
    constexpr float Units = 4096.0f;           // VOXEL_LAND_WATER_MAP_UNITS
    constexpr uint32_t BodyNone = 0u;
    constexpr uint32_t BodySea = 1u;
    constexpr uint32_t BodyLake0 = 2u;
    constexpr uint32_t MaxBody = 0xffffu;
    constexpr uint16_t None16 = 0;   // BodyNone as the build's 16-bit cells hold it

    struct FStats
    {
        int Lakes = 0;           // lakes in the map (kept lakes found, plus any unnamed)
        int Unnamed = 0;         // lakes no kept lake names
        int Dropped = 0;         // lakes past the 16-bit ids (none expected)
        int SeaCells = 0;        // interior cells of each kind
        int LakeCells = 0;
        int NearCells = 0;       // land cells within the reach of a body
    };

    /** The cell (VoxelLandWaterMap.ush's layout): the body and the distance in cells. */
    inline uint32_t Pack(uint32_t Body, double DistanceCells)
    {
        const double Q = std::min(std::max(std::floor(DistanceCells * double(Units) + 0.5), -32767.0), 32767.0);
        return (Body & 0xffffu) | (uint32_t(int(Q) + 32768) << 16u);
    }

    inline uint32_t BodyOf(uint32_t Cell) { return Cell & 0xffffu; }
    inline double CellsOf(uint32_t Cell) { return double(int(Cell >> 16u) - 32768) / double(Units); }

    /** Builds the map. Height, Attr, Water: the bake's (6 faces of (N + 2 Pad)^2 cells; Water may be
     *  null: no lakes). SeaBit: the sea-connected bit in Attr. LakeCells, LakeLevels: the kept
     *  lakes' id cells (padded indices) and levels, LakeCount of them. Out: the cells (the bake's
     *  layout) and the levels by body. Both(A, B) runs the two propagations (inside the bodies,
     *  and on the land: they touch disjoint cells), together or one after the other. */
    template <typename FBoth>
    inline FStats Build(int N, int Pad, const float* Height, const uint16_t* Attr, uint16_t SeaBit, const float* Water,
        const uint32_t* LakeCells, const float* LakeLevels, int LakeCount,
        std::vector<uint32_t>& OutCells, std::vector<float>& OutLevels, FBoth&& Both)
    {
        FStats Stats;
        const int S = N + 2 * Pad;
        OutCells.assign(size_t(6) * S * S, Pack(BodyNone, -double(ReachCells)));
        OutLevels.assign(size_t(BodyLake0) + size_t(std::max(LakeCount, 0)), 0.0f);
        for (int k = 0; k < LakeCount; k++) OutLevels[size_t(BodyLake0) + k] = LakeLevels ? LakeLevels[k] : 0.0f;
        if (N <= 0 || !Height || !Attr) return Stats;
        auto Padded = [S, Pad](int F, int I, int J) { return (F * S + J + Pad) * S + I + Pad; };
        auto Interior = [N](int F, int I, int J) { return (F * N + J) * N + I; };
        const int Cells = 6 * N * N;

        // Across each face edge: edge e of face f, cell k along it, the interior cell next to it.
        std::vector<int> Across(size_t(24) * N);
        for (int F = 0; F < 6; F++)
            for (int K = 0; K < N; K++)
            {
                const int Apron[4][2] = { { N, K }, { -1, K }, { K, N }, { K, -1 } };
                for (int E = 0; E < 4; E++)
                {
                    int F2 = 0, I2 = 0, J2 = 0;
                    VoxelLandSea::Detail::CellOf(F, Apron[E][0], Apron[E][1], N, F2, I2, J2);
                    Across[size_t(F * 4 + E) * N + K] = Interior(F2, I2, J2);
                }
            }
        auto Neighbours = [&](int Cell, int Out[4])
        {
            const int F = Cell / (N * N), J = (Cell / N) % N, I = Cell % N;
            Out[0] = I + 1 < N ? Cell + 1 : Across[size_t(F * 4 + 0) * N + J];
            Out[1] = I > 0 ? Cell - 1 : Across[size_t(F * 4 + 1) * N + J];
            Out[2] = J + 1 < N ? Cell + N : Across[size_t(F * 4 + 2) * N + I];
            Out[3] = J > 0 ? Cell - N : Across[size_t(F * 4 + 3) * N + I];
        };
        auto PaddedOf = [&](int Cell) { return Padded(Cell / (N * N), Cell % N, (Cell / N) % N); };

        // The cells' centres (unit directions) from each face's tangents.
        std::vector<double> Tan(static_cast<size_t>(N));
        for (int i = 0; i < N; i++) Tan[size_t(i)] = std::tan(VoxelLandSea::Detail::CellCentre(i, N) * 0.7853981633974483);
        auto Centre = [&](int Cell, double D[3])
        {
            const int F = Cell / (N * N), J = (Cell / N) % N, I = Cell % N;
            double A[9];
            VoxelLandSea::Detail::Face(F, A);
            const double TU = Tan[size_t(I)], TV = Tan[size_t(J)];
            double L = 0.0;
            for (int c = 0; c < 3; c++) { D[c] = A[c] + A[3 + c] * TU + A[6 + c] * TV; L += D[c] * D[c]; }
            L = 1.0 / std::sqrt(L);
            for (int c = 0; c < 3; c++) D[c] *= L;
        };
        auto Arc = [](const double A[3], const double B[3])
        {
            const double CX = A[1] * B[2] - A[2] * B[1], CY = A[2] * B[0] - A[0] * B[2], CZ = A[0] * B[1] - A[1] * B[0];
            return std::atan2(std::sqrt(CX * CX + CY * CY + CZ * CZ), A[0] * B[0] + A[1] * B[1] + A[2] * B[2]);
        };

        // The bodies.
        // (16 bits a cell: the ids are; N 1024 holds 6.3 M cells.)
        std::vector<uint16_t> Body(size_t(Cells), None16);
        std::vector<int> Queue;
        Queue.reserve(1 << 12);
        // The kept lakes by their id cells' interior cells.
        std::unordered_map<int, int> LakeAt;   // interior cell -> kept lake + 1 (the id cells)
        if (Water && LakeCells && LakeCount > 0)
        {
            for (int k = 0; k < LakeCount; k++)
            {
                const int Seed = int(LakeCells[k]);
                int F = Seed / (S * S), J = (Seed / S) % S - Pad, I = Seed % S - Pad;
                if (F < 0 || F >= 6) continue;
                if (I < 0 || I >= N || J < 0 || J >= N)
                {
                    int F2 = 0, I2 = 0, J2 = 0;
                    VoxelLandSea::Detail::CellOf(F, I, J, N, F2, I2, J2);
                    F = F2; I = I2; J = J2;
                }
                const int Key = Interior(F, I, J);
                const auto Found = LakeAt.find(Key);
                if (Found == LakeAt.end() || Found->second > k + 1) LakeAt[Key] = k + 1;
            }
        }
        std::vector<int> Member;
        for (int Cell = 0; Cell < Cells; Cell++)
        {
            const int P = PaddedOf(Cell);
            if ((Attr[P] & SeaBit) != 0)
            {
                Body[size_t(Cell)] = uint16_t(BodySea);
                Stats.SeaCells++;
            }
        }
        if (Water)
        {
            std::vector<unsigned char> Seen(size_t(Cells), 0);
            for (int Start = 0; Start < Cells; Start++)
            {
                if (Seen[size_t(Start)] || Body[size_t(Start)] != None16) continue;
                const float Level = Water[PaddedOf(Start)];
                if (!(Level > -1.0e30f)) continue;
                // The lake's cells: joined at its level, not the sea's.
                Member.clear();
                Seen[size_t(Start)] = 1;
                Queue.clear();
                Queue.push_back(Start);
                int Named = 0;
                for (size_t Head = 0; Head < Queue.size(); Head++)
                {
                    const int Cell = Queue[Head];
                    Member.push_back(Cell);
                    if (!LakeAt.empty())
                    {
                        const auto Found = LakeAt.find(Cell);
                        if (Found != LakeAt.end() && (Named == 0 || Found->second < Named)) Named = Found->second;
                    }
                    int Next[4];
                    Neighbours(Cell, Next);
                    for (int E = 0; E < 4; E++)
                    {
                        const int Other = Next[E];
                        if (Seen[size_t(Other)] || Body[size_t(Other)] != None16 || Water[PaddedOf(Other)] != Level) continue;
                        Seen[size_t(Other)] = 1;
                        Queue.push_back(Other);
                    }
                }
                uint32_t Id = 0;
                // (A kept lake past the 16-bit ids is dropped and counted, not wrapped into another
                // body's id or none's.)
                if (Named > 0)
                    Id = BodyLake0 + uint32_t(Named - 1) <= MaxBody ? BodyLake0 + uint32_t(Named - 1) : 0u;
                else
                {
                    Stats.Unnamed++;
                    if (OutLevels.size() <= size_t(MaxBody))
                    {
                        Id = uint32_t(OutLevels.size());
                        OutLevels.push_back(Level);
                    }
                }
                if (Id == 0)
                {
                    Stats.Dropped++;
                    continue;
                }
                Stats.Lakes++;
                for (const int Cell : Member) Body[size_t(Cell)] = uint16_t(Id);
                Stats.LakeCells += int(Member.size());
            }
        }

        // The distances (radians on the unit sphere) and the boundary points they reach.
        const double CellArc = 1.5707963267948966 / double(N);
        const double Reach = double(ReachCells) * CellArc;
        std::vector<float> Dist(size_t(Cells), 3.0e38f);
        std::vector<int> Point(size_t(Cells), -1);       // index into Points
        std::vector<uint16_t> Near(size_t(Cells), None16);   // a land cell's body
        std::vector<double> Points;                       // boundary points, 3 doubles each
        std::vector<uint16_t> PointBody;                  // each point's body (a land cell's when it takes it)
        std::vector<int> Origin(size_t(Cells), -1);       // a boundary cell's first own point
        std::vector<unsigned char> OriginCount(size_t(Cells), 0);
        Points.reserve(1 << 16);
        using FEntry = std::pair<float, int>;
        auto Propagate = [&](std::vector<FEntry>& Seeds, bool bInside)
        {
            std::priority_queue<FEntry, std::vector<FEntry>, std::greater<FEntry>> Heap(std::greater<FEntry>(), std::move(Seeds));
            while (!Heap.empty())
            {
                const FEntry Top = Heap.top();
                Heap.pop();
                const int Cell = Top.second;
                if (Top.first > Dist[size_t(Cell)]) continue;
                // The points it offers: its own boundary's, all of them, where it is on a boundary (a
                // corner cell has two or more, each nearest to a different side), else the one it
                // carries.
                const int First = Origin[size_t(Cell)] >= 0 ? Origin[size_t(Cell)] : Point[size_t(Cell)];
                const int Last = Origin[size_t(Cell)] >= 0 ? First + int(OriginCount[size_t(Cell)]) : First + 1;
                // The cells within two 4-connected steps (the 8 around it and the 4 two cells out):
                // 4 alone left the nearest point behind by up to 0.4 of a cell.
                int Next[20];
                Neighbours(Cell, Next);
                for (int E = 0; E < 4; E++) Neighbours(Next[E], Next + 4 + 4 * E);
                for (int E = 0; E < 20; E++)
                {
                    const int Other = Next[E];
                    if (Other == Cell) continue;
                    // Inside: the body's own cells; outside: land.
                    if (bInside ? Body[size_t(Other)] != Body[size_t(Cell)] : Body[size_t(Other)] != None16) continue;
                    double C[3];
                    Centre(Other, C);
                    for (int Q = First; Q < Last; Q++)
                    {
                        const double A = Arc(C, &Points[size_t(Q) * 3]);
                        if (A > Reach || !(float(A) < Dist[size_t(Other)])) continue;
                        Dist[size_t(Other)] = float(A);
                        Point[size_t(Other)] = Q;
                        if (!bInside) Near[size_t(Other)] = PointBody[size_t(Q)];
                        Heap.push(FEntry(float(A), Other));
                    }
                }
            }
        };
        // The seeds: each cell next to a cell of another body keeps the nearest midpoint (inside a
        // body; on land, of a body, whose body it takes).
        std::vector<FEntry> InsideSeeds, OutsideSeeds;
        for (int Cell = 0; Cell < Cells; Cell++)
        {
            const uint16_t B = Body[size_t(Cell)];
            int Next[4];
            Neighbours(Cell, Next);
            double C[3];
            bool bCentre = false;
            for (int E = 0; E < 4; E++)
            {
                const int Other = Next[E];
                const uint16_t OB = Body[size_t(Other)];
                if (OB == B) continue;
                // On land only a body's side counts (land next to land is no boundary).
                if (B == None16 && OB == None16) continue;
                if (!bCentre) { Centre(Cell, C); bCentre = true; }
                double O[3], M[3];
                Centre(Other, O);
                double L = 0.0;
                for (int c = 0; c < 3; c++) { M[c] = C[c] + O[c]; L += M[c] * M[c]; }
                L = 1.0 / std::sqrt(L);
                for (int c = 0; c < 3; c++) M[c] *= L;
                const double A = Arc(C, M);
                const int Index = int(PointBody.size());
                Points.insert(Points.end(), { M[0], M[1], M[2] });
                PointBody.push_back(uint16_t(B == None16 ? OB : B));
                if (Origin[size_t(Cell)] < 0) Origin[size_t(Cell)] = Index;
                OriginCount[size_t(Cell)]++;
                if (!(float(A) < Dist[size_t(Cell)])) continue;
                Dist[size_t(Cell)] = float(A);
                Point[size_t(Cell)] = Index;
                if (B == None16) Near[size_t(Cell)] = OB;
            }
            if (Point[size_t(Cell)] >= 0) (B == None16 ? OutsideSeeds : InsideSeeds).push_back(FEntry(Dist[size_t(Cell)], Cell));
        }
        Both([&]() { Propagate(InsideSeeds, true); }, [&]() { Propagate(OutsideSeeds, false); });

        // Each padded cell: its interior cell's, or for an apron cell the interior cell holding its
        // centre's.
        auto CellWord = [&](int Cell) -> uint32_t
        {
            const uint32_t B = Body[size_t(Cell)];
            const bool bReached = Point[size_t(Cell)] >= 0;
            const double DCells = bReached ? double(Dist[size_t(Cell)]) / CellArc : double(ReachCells);
            if (B != BodyNone) return Pack(B, DCells);
            if (bReached && Near[size_t(Cell)] != None16) return Pack(Near[size_t(Cell)], -DCells);
            return Pack(BodyNone, -double(ReachCells));
        };
        for (int Cell = 0; Cell < Cells; Cell++)
            if (Body[size_t(Cell)] == None16 && Point[size_t(Cell)] >= 0 && Near[size_t(Cell)] != None16) Stats.NearCells++;
        for (int F = 0; F < 6; F++)
            for (int J = -Pad; J < N + Pad; J++)
                for (int I = -Pad; I < N + Pad; I++)
                {
                    int Cell = 0;
                    if (I >= 0 && I < N && J >= 0 && J < N)
                        Cell = Interior(F, I, J);
                    else
                    {
                        int F2 = 0, I2 = 0, J2 = 0;
                        VoxelLandSea::Detail::CellOf(F, I, J, N, F2, I2, J2);
                        Cell = Interior(F2, I2, J2);
                    }
                    OutCells[size_t(Padded(F, I, J))] = CellWord(Cell);
                }
        return Stats;
    }

    /** The build with the propagations one after the other. */
    inline FStats Build(int N, int Pad, const float* Height, const uint16_t* Attr, uint16_t SeaBit, const float* Water,
        const uint32_t* LakeCells, const float* LakeLevels, int LakeCount,
        std::vector<uint32_t>& OutCells, std::vector<float>& OutLevels)
    {
        return Build(N, Pad, Height, Attr, SeaBit, Water, LakeCells, LakeLevels, LakeCount, OutCells, OutLevels,
            [](auto&& A, auto&& B) { A(); B(); });
    }
}
