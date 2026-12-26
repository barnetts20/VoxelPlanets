// The coarse water map's check (WM1, Design/WaterMap.md section 1): the plugin's build
// (VoxelLandWaterMap.h) and sampler (VoxelLandWaterMap.ush) on a dumped bake (the heights and the
// kept lakes' levels of `solve_harness N Tag dump RadiusM`), against brute force.
//
// g++ -O2 -std=c++20 -pthread $(<VoxelPlanets>/Tools/include_flags.sh) -I. watermap_check.cpp -o watermap_check
//
// watermap_check Tag N RadiusM [ppm]
//   1. the bodies: every sea-connected cell the sea's, every kept lake cell its lake's, the land's
//      bodies within the reach;
//   2. the distances against the exact nearest boundary midpoint (brute force over the cells within
//      the reach and a cell, on the same face away from its edges, and across the faces' edges);
//   3. the sampler: continuity across the faces' edges and corners, its gradient against central
//      differences, the cells' own values at their centres;
//   4. the time.
// With "ppm": Tag_watermap.ppm, the six faces' bodies and distances (the sea blue, lakes cyan, land
// near a body tinted by its body, deeper colours inside; the zero line black).
#include "VoxelShaderCompat.h"
#include <algorithm>
#include <chrono>
#include <cstdio>
#include <cstring>
#include <map>
#include <random>
#include <string>
#include <thread>

namespace VoxelShader
{
#include "VoxelCubeSphere.ush"
    struct FWaterMapHost
    {
        const uint32_t* LandWaterMap = nullptr;
        const float* LandWaterLevel = nullptr;
#include "VoxelLandWaterMap.ush"
    };
}
#include "VoxelLandWaterMap.h"

using namespace VoxelShader;

static std::vector<char> ReadFile(const std::string& Name)
{
    FILE* F = fopen(Name.c_str(), "rb");
    if (!F) { printf("missing %s\n", Name.c_str()); exit(1); }
    fseek(F, 0, SEEK_END); const long L = ftell(F); fseek(F, 0, SEEK_SET);
    std::vector<char> B(L); if (fread(B.data(), 1, L, F) != (size_t)L) exit(1); fclose(F);
    return B;
}

static int Fails = 0;
#define CHECK(Cond, ...) do { if (!(Cond)) { Fails++; if (Fails < 20) { printf("FAIL: "); printf(__VA_ARGS__); printf("\n"); } } } while (0)

int main(int argc, char** argv)
{
    if (argc < 4) { printf("watermap_check Tag N RadiusM [ppm]\n"); return 2; }
    const std::string Tag = argv[1];
    const int N = atoi(argv[2]);
    const double RadiusM = atof(argv[3]);
    const bool bPpm = argc > 4 && std::string(argv[4]) == "ppm";
    const int Pad = 4, S = N + 2 * Pad;
    const size_t Count = size_t(6) * S * S;
    std::vector<float> Height(Count), Water(Count);
    {
        auto H = ReadFile(Tag + "_height.f32"), W = ReadFile(Tag + "_water.f32");
        if (H.size() != Count * 4 || W.size() != Count * 4) { printf("size mismatch\n"); return 2; }
        std::memcpy(Height.data(), H.data(), H.size());
        std::memcpy(Water.data(), W.data(), W.size());
    }
    // The sea bit as the bake marks it (FVoxelLandBake::BuildSeaConnected).
    const uint16_t SeaBit = 1u << 11;
    std::vector<uint16_t> Attr(Count, 0);
    const VoxelLandSea::FStats Sea = VoxelLandSea::Mark(N, Pad, Height.data(), Attr.data(), SeaBit, 0.02, 3, Water.data(), 3.0f);
    // The kept lakes as the bake lists them: each its lowest padded cell (FVoxelLandLake::Cell), in
    // that order, its level.
    std::vector<uint32_t> LakeCells;
    std::vector<float> LakeLevels;
    {
        std::vector<int> Seeds;
        for (size_t c = 0; c < Count; c++)
        {
            const int J = int(c / S % S) - Pad, I = int(c % S) - Pad;
            if (I < 0 || I >= N || J < 0 || J >= N || !(Water[c] > -1e30f)) continue;
            Seeds.push_back(int(c));
        }
        std::vector<unsigned char> Taken(Count, 0);
        for (const int Seed : Seeds)
        {
            if (Taken[size_t(Seed)]) continue;
            std::vector<unsigned char> One;
            VoxelLandSea::FloodLakes(N, Pad, Water.data(), { Seed }, One);
            for (size_t c = 0; c < Count; c++) if (One[c]) Taken[c] = 1;
            LakeCells.push_back(uint32_t(Seed));
            LakeLevels.push_back(Water[size_t(Seed)]);
        }
    }
    printf("planet %s: N %d, R %.0f km; %d sea cells in %d regions; %zu lakes\n", Tag.c_str(), N, RadiusM / 1000, Sea.SeaCells, Sea.SeaRegions, LakeCells.size());

    std::vector<uint32_t> Map;
    std::vector<float> Levels;
    const auto T0 = std::chrono::steady_clock::now();
    const VoxelLandWaterMap::FStats St = VoxelLandWaterMap::Build(N, Pad, Height.data(), Attr.data(), SeaBit, Water.data(),
        LakeCells.data(), LakeLevels.data(), int(LakeCells.size()), Map, Levels);
    const double Seconds = std::chrono::duration<double>(std::chrono::steady_clock::now() - T0).count();
    printf("built in %.2f s (one thread): %d lakes (%d unnamed, %d dropped), %d sea cells, %d lake cells, %d land cells near a body\n",
        Seconds, St.Lakes, St.Unnamed, St.Dropped, St.SeaCells, St.LakeCells, St.NearCells);
    CHECK(St.Unnamed == 0 && St.Dropped == 0, "unnamed %d dropped %d", St.Unnamed, St.Dropped);
    {
        // The two propagations on two threads (as the plugin runs them) give the same map.
        std::vector<uint32_t> Map2;
        std::vector<float> Levels2;
        const auto T1 = std::chrono::steady_clock::now();
        VoxelLandWaterMap::Build(N, Pad, Height.data(), Attr.data(), SeaBit, Water.data(), LakeCells.data(), LakeLevels.data(), int(LakeCells.size()),
            Map2, Levels2, [](auto&& A, auto&& B) { std::thread T(A); B(); T.join(); });
        const double Seconds2 = std::chrono::duration<double>(std::chrono::steady_clock::now() - T1).count();
        printf("built again with the propagations on two threads in %.2f s: %s\n", Seconds2, Map2 == Map && Levels2 == Levels ? "the same map" : "DIFFERENT");
        CHECK(Map2 == Map && Levels2 == Levels, "two threads differ");
    }

    auto Padded = [&](int F, int I, int J) { return size_t((F * S + J + Pad) * S + I + Pad); };
    auto Dir = [&](int F, double I, double J, double D[3])
    {
        double A[9]; VoxelLandSea::Detail::Face(F, A);
        const double TU = std::tan((-1.0 + (2.0 * I + 1.0) / N) * 0.7853981633974483), TV = std::tan((-1.0 + (2.0 * J + 1.0) / N) * 0.7853981633974483);
        double L = 0; for (int c = 0; c < 3; c++) { D[c] = A[c] + A[3 + c] * TU + A[6 + c] * TV; L += D[c] * D[c]; }
        L = std::sqrt(L); for (int c = 0; c < 3; c++) D[c] /= L;
    };
    auto Arc = [](const double* A, const double* B) {
        const double CX = A[1] * B[2] - A[2] * B[1], CY = A[2] * B[0] - A[0] * B[2], CZ = A[0] * B[1] - A[1] * B[0];
        return std::atan2(std::sqrt(CX * CX + CY * CY + CZ * CZ), A[0] * B[0] + A[1] * B[1] + A[2] * B[2]); };
    const double CellArc = 1.5707963267948966 / N;

    // 1. The bodies.
    {
        int Bad = 0, LakeBad = 0;
        for (int F = 0; F < 6; F++) for (int J = 0; J < N; J++) for (int I = 0; I < N; I++)
        {
            const size_t P = Padded(F, I, J);
            const uint32_t B = VoxelLandWaterMap::BodyOf(Map[P]);
            const double D = VoxelLandWaterMap::CellsOf(Map[P]);
            if (Attr[P] & SeaBit) { if (B != 1u || D < 0) Bad++; }
            else if (Water[P] > -1e30f) { if (B < 2u || D < 0 || Levels[B] != Water[P]) LakeBad++; }
            else if (B != 0u && D > 0) Bad++;
        }
        CHECK(Bad == 0 && LakeBad == 0, "bodies: %d sea/land cells wrong, %d lake cells wrong", Bad, LakeBad);
        printf("1. bodies: %d wrong sea/land cells, %d wrong lake cells\n", Bad, LakeBad);
    }

    // 2. The distances against brute force (cells away from the faces' edges: the window stays on
    //    the face), the error in cells.
    {
        std::mt19937 Rng(7);
        double MaxErr = 0, SumErr = 0; int Tested = 0, BodyWrong = 0;
        std::vector<double> Errs;
        const int Win = VoxelLandWaterMap::ReachCells + 2;
        auto BodyAt = [&](int F, int I, int J) -> int {
            const size_t P = Padded(F, I, J);
            if (Attr[P] & SeaBit) return 1;
            if (Water[P] > -1e30f) return int(VoxelLandWaterMap::BodyOf(Map[P]));
            return 0; };
        for (int t = 0; t < 400000 && Tested < 20000; t++)
        {
            const int F = int(Rng() % 6), I = Win + int(Rng() % (N - 2 * Win)), J = Win + int(Rng() % (N - 2 * Win));
            const int B = BodyAt(F, I, J);
            const uint32_t Cell = Map[Padded(F, I, J)];
            // Only cells within the reach of some boundary.
            const double Got = VoxelLandWaterMap::CellsOf(Cell);
            if (std::fabs(Got) >= VoxelLandWaterMap::ReachCells - 1e-3) continue;
            double C[3]; Dir(F, I, J, C);
            double Best = 1e9; int BestBody = 0;
            for (int j = J - Win; j <= J + Win; j++) for (int i = I - Win; i <= I + Win; i++)
            {
                const int Bi = BodyAt(F, i, j);
                // The midpoints with each 4-neighbour of another body, on the boundary of B (inside)
                // or of any body (outside, from land).
                const int Nb[4][2] = { { 1, 0 }, { -1, 0 }, { 0, 1 }, { 0, -1 } };
                for (int e = 0; e < 4; e++)
                {
                    const int i2 = i + Nb[e][0], j2 = j + Nb[e][1];
                    const int Bo = BodyAt(F, i2, j2);
                    if (Bo == Bi) continue;
                    bool bUse;
                    if (B != 0) bUse = (Bi == B) != (Bo == B);           // its own body's boundary
                    else bUse = (Bi == 0 && Bo != 0) || (Bo == 0 && Bi != 0);   // any body's against land
                    if (!bUse) continue;
                    double M[3]; Dir(F, 0.5 * (i + i2), 0.5 * (j + j2), M);
                    const double A = Arc(C, M) / CellArc;
                    if (A < Best) { Best = A; BestBody = Bi != 0 ? Bi : Bo; }
                }
            }
            if (Best >= VoxelLandWaterMap::ReachCells - 0.25) continue;
            const double Err = std::fabs(std::fabs(Got) - Best);
            if (Err > 0.15 && getenv("VERBOSE")) printf("   cell %d %d %d body %d (map %u) got %.3f brute %.3f\n", F, I, J, B, VoxelLandWaterMap::BodyOf(Cell), Got, Best);
            Errs.push_back(Err);
            MaxErr = std::max(MaxErr, Err); SumErr += Err; Tested++;
            if (B == 0 && int(VoxelLandWaterMap::BodyOf(Cell)) != BestBody && Best < 3.0) BodyWrong++;
        }
        std::sort(Errs.begin(), Errs.end());
        const double P99 = Errs.empty() ? 0.0 : Errs[size_t(0.99 * (Errs.size() - 1))];
        printf("2. distances: %d cells, error mean %.4f p99 %.4f max %.4f cells; land's nearest body differing from brute force: %d\n",
            Tested, SumErr / std::max(Tested, 1), P99, MaxErr, BodyWrong);
        CHECK(MaxErr < 0.2 && P99 < 0.01, "distance error %.3f cells (p99 %.4f)", MaxErr, P99);
    }

    // 3. The sampler.
    FWaterMapHost Host;
    Host.LandWaterMap = Map.data();
    Host.LandWaterLevel = Levels.data();
    const double CellM = 1.5707963267948966 * RadiusM / N;
    {
        // Across the faces' edges: pairs of points a metre apart straddling an edge (on every edge,
        // at many places), the jump in distance, against the field's own slope (<= 1).
        std::mt19937 Rng(11);
        double MaxJump = 0; int Pairs = 0, BodyJumps = 0;
        for (int t = 0; t < 200000; t++)
        {
            const int F = int(Rng() % 6);
            const double Along = (Rng() % 100000) / 100000.0 * 2.0 - 1.0;
            const int E = int(Rng() % 4);
            // The edge point and a step across it of 1 m.
            double A[9]; VoxelLandSea::Detail::Face(F, A);
            const double TU = E < 2 ? (E == 0 ? 1.0 : -1.0) : std::tan(Along * 0.7853981633974483);
            const double TV = E < 2 ? std::tan(Along * 0.7853981633974483) : (E == 2 ? 1.0 : -1.0);
            double P[3]; for (int c = 0; c < 3; c++) P[c] = A[c] + A[3 + c] * TU + A[6 + c] * TV;
            double L = std::sqrt(P[0] * P[0] + P[1] * P[1] + P[2] * P[2]); for (int c = 0; c < 3; c++) P[c] /= L;
            // Across: along the face's axis normal to the edge.
            const int Ax = E < 2 ? 3 : 6; const double Sg = (E == 0 || E == 2) ? 1.0 : -1.0;
            double T[3]; for (int c = 0; c < 3; c++) T[c] = A[Ax + c] * Sg;
            const double Dot = T[0] * P[0] + T[1] * P[1] + T[2] * P[2];
            for (int c = 0; c < 3; c++) T[c] -= Dot * P[c];
            L = std::sqrt(T[0] * T[0] + T[1] * T[1] + T[2] * T[2]); for (int c = 0; c < 3; c++) T[c] /= L;
            const double H = 0.5 / RadiusM;
            const float3 Q0((float)(P[0] - T[0] * H), (float)(P[1] - T[1] * H), (float)(P[2] - T[2] * H));
            const float3 Q1((float)(P[0] + T[0] * H), (float)(P[1] + T[1] * H), (float)(P[2] + T[2] * H));
            const auto S0 = Host.VoxelLandWaterMapAt(Q0, (uint)N, (uint)Pad, (float)RadiusM);
            const auto S1 = Host.VoxelLandWaterMapAt(Q1, (uint)N, (uint)Pad, (float)RadiusM);
            if (S0.Body == 0u && S1.Body == 0u) continue;
            if (S0.Body != S1.Body) { BodyJumps++; continue; }
            if (std::fabs(S0.Distance) > 0.99 * VoxelLandWaterMap::ReachCells * CellM && std::fabs(S1.Distance) > 0.99 * VoxelLandWaterMap::ReachCells * CellM) continue;
            MaxJump = std::max(MaxJump, (double)std::fabs(S1.Distance - S0.Distance));
            Pairs++;
        }
        printf("3a. across the faces' edges: %d pairs 1 m apart near water, largest change %.2f m (cells %.0f m); body changes %d\n", Pairs, MaxJump, CellM, BodyJumps);
        CHECK(MaxJump < 0.25 * CellM, "edge jump %.1f m", MaxJump);
    }
    {
        // The gradient against central differences 1 m apart (in the face away from edges), and its
        // length (about 1 where the distance was propagated).
        std::mt19937 Rng(13);
        double MaxRel = 0, LenSum = 0; int Tested = 0;
        for (int t = 0; t < 400000 && Tested < 20000; t++)
        {
            const int F = int(Rng() % 6);
            const double I = 8 + (Rng() % 1000000) / 1000000.0 * (N - 16), J = 8 + (Rng() % 1000000) / 1000000.0 * (N - 16);
            double D[3]; Dir(F, I, J, D);   // (a continuous cell coordinate: cell K's centre at K)
            const float3 Q((float)D[0], (float)D[1], (float)D[2]);
            const auto S0 = Host.VoxelLandWaterMapAt(Q, (uint)N, (uint)Pad, (float)RadiusM);
            if (S0.Body == 0u || std::fabs(S0.Distance) > 0.9 * VoxelLandWaterMap::ReachCells * CellM) continue;
            // The bilinear's slope steps at the cells' lines: only points whose differences stay
            // inside one square of cell centres (I, J here are continuous cell coordinates).
            {
                const double Margin = 0.02;
                const double FxI = I - std::floor(I), FyJ = J - std::floor(J);
                if (FxI < Margin || FxI > 1.0 - Margin || FyJ < Margin || FyJ > 1.0 - Margin) continue;
            }
            // Two tangent directions.
            double E1[3] = { -D[1], D[0], 0 }; if (std::fabs(D[2]) > 0.9) { E1[0] = 0; E1[1] = -D[2]; E1[2] = D[1]; }
            double L = std::sqrt(E1[0] * E1[0] + E1[1] * E1[1] + E1[2] * E1[2]); for (int c = 0; c < 3; c++) E1[c] /= L;
            const double E2[3] = { D[1] * E1[2] - D[2] * E1[1], D[2] * E1[0] - D[0] * E1[2], D[0] * E1[1] - D[1] * E1[0] };
            const double H = 20.0 / RadiusM;   // 20 m (float directions resolve ~0.1 m at 1000 km)
            double Num[2]; bool bSame = true;
            for (int k = 0; k < 2; k++)
            {
                const double* E = k == 0 ? E1 : E2;
                const float3 QP((float)(D[0] + E[0] * H), (float)(D[1] + E[1] * H), (float)(D[2] + E[2] * H));
                const float3 QM((float)(D[0] - E[0] * H), (float)(D[1] - E[1] * H), (float)(D[2] - E[2] * H));
                const auto SP = Host.VoxelLandWaterMapAt(QP, (uint)N, (uint)Pad, (float)RadiusM);
                const auto SM = Host.VoxelLandWaterMapAt(QM, (uint)N, (uint)Pad, (float)RadiusM);
                if (SP.Body != S0.Body || SM.Body != S0.Body) bSame = false;
                Num[k] = (SP.Distance - SM.Distance) / 40.0;
            }
            if (!bSame) continue;
            const double A0 = S0.Gradient.x * E1[0] + S0.Gradient.y * E1[1] + S0.Gradient.z * E1[2];
            const double A1 = S0.Gradient.x * E2[0] + S0.Gradient.y * E2[1] + S0.Gradient.z * E2[2];
            const double Err = std::hypot(A0 - Num[0], A1 - Num[1]);
            const double Mag = std::max(std::hypot(Num[0], Num[1]), 0.05);
            MaxRel = std::max(MaxRel, Err / Mag);
            LenSum += std::hypot(A0, A1);
            Tested++;
        }
        printf("3b. gradient against central differences: %d points, largest error %.3f of its length; mean length %.3f\n", Tested, MaxRel, LenSum / std::max(Tested, 1));
        CHECK(MaxRel < 0.1, "gradient error %.3f", MaxRel);
    }
    {
        // At the cells' centres the sampler gives the cell (its body, its distance).
        std::mt19937 Rng(17);
        int Bad = 0;
        for (int t = 0; t < 20000; t++)
        {
            const int F = int(Rng() % 6), I = 2 + int(Rng() % (N - 4)), J = 2 + int(Rng() % (N - 4));
            double D[3]; Dir(F, I, J, D);
            const auto Sm = Host.VoxelLandWaterMapAt(float3((float)D[0], (float)D[1], (float)D[2]), (uint)N, (uint)Pad, (float)RadiusM);
            const uint32_t Cell = Map[Padded(F, I, J)];
            // (A land cell's centre next to another body's water cell is that body's, as a point
            // next to a lake's cell is the lake's: only where it keeps the cell's body is it checked.)
            const bool bWater = VoxelLandWaterMap::CellsOf(Cell) > 0.0;
            if (!bWater && Sm.Body != VoxelLandWaterMap::BodyOf(Cell)) continue;
            if (VoxelLandWaterMap::BodyOf(Cell) == 0u) continue;
            if (Sm.Body != VoxelLandWaterMap::BodyOf(Cell) || std::fabs(Sm.Distance - VoxelLandWaterMap::CellsOf(Cell) * CellM) > 0.01 * CellM
                || std::fabs(Sm.Inside - std::max(VoxelLandWaterMap::CellsOf(Cell), 0.0) * CellM) > 0.01 * CellM) Bad++;
        }
        printf("3c. at the cells' centres: %d of 20000 differ from the cell\n", Bad);
        CHECK(Bad == 0, "centres %d", Bad);
    }

    if (bPpm)
    {
        // The six faces in a 3 x 2 sheet, a pixel a cell.
        const int W = 3 * N, H = 2 * N;
        std::vector<unsigned char> Img(size_t(W) * H * 3, 0);
        for (int F = 0; F < 6; F++) for (int J = 0; J < N; J++) for (int I = 0; I < N; I++)
        {
            const uint32_t Cell = Map[Padded(F, I, J)];
            const uint32_t B = VoxelLandWaterMap::BodyOf(Cell);
            const double D = VoxelLandWaterMap::CellsOf(Cell) / VoxelLandWaterMap::ReachCells;   // -1 .. 1
            const float Hh = Height[Padded(F, I, J)];
            float R, G, Bc;
            const float Grey = 0.35f + 0.4f * std::clamp(Hh / 3000.0f, 0.0f, 1.0f);
            if (B == 0u) { R = G = Bc = Grey; }
            else if (D >= 0) { const float K = 0.5f + 0.5f * (float)D; if (B == 1u) { R = 0.1f; G = 0.25f * (1 - K) + 0.15f; Bc = 0.5f + 0.4f * (1 - K); } else { R = 0.1f; G = 0.75f - 0.35f * K; Bc = 0.85f - 0.2f * K; } }
            else { const float K = 1.0f + (float)D; if (B == 1u) { R = Grey * (1 - 0.5f * K); G = Grey * (1 - 0.3f * K); Bc = Grey + (1 - Grey) * 0.5f * K; } else { R = Grey * (1 - 0.6f * K); G = Grey + (1 - Grey) * 0.4f * K; Bc = Grey + (1 - Grey) * 0.4f * K; } }
            if (std::fabs(VoxelLandWaterMap::CellsOf(Cell)) < 0.51) { R *= 0.4f; G *= 0.4f; Bc *= 0.4f; }
            const int X = (F % 3) * N + I, Y = (F / 3) * N + (N - 1 - J);
            unsigned char* Px = &Img[(size_t(Y) * W + X) * 3];
            Px[0] = (unsigned char)(255 * std::clamp(R, 0.0f, 1.0f)); Px[1] = (unsigned char)(255 * std::clamp(G, 0.0f, 1.0f)); Px[2] = (unsigned char)(255 * std::clamp(Bc, 0.0f, 1.0f));
        }
        FILE* Fo = fopen((Tag + "_watermap.ppm").c_str(), "wb");
        fprintf(Fo, "P6\n%d %d\n255\n", W, H); fwrite(Img.data(), 1, Img.size(), Fo); fclose(Fo);
        printf("wrote %s_watermap.ppm\n", Tag.c_str());
    }
    printf("fails=%d\n", Fails);
    return Fails ? 1 : 0;
}
