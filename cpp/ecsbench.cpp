// Command ecsbench: cold/warm single-shuffle timings (median of 3), same instances as the Go benchmark.
#include "ecs.hpp"
#include <algorithm>
#include <chrono>
#include <cstdio>
#include <random>
#include <vector>

static double msSince(std::chrono::steady_clock::time_point t0) {
    return std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
}

int main() {
    struct Cfg { const char* name; std::vector<int> counts; std::vector<int> caps; };
    auto rep = [](int n, int v) { return std::vector<int>(n, v); };
    auto seq = [](int a, int b) { std::vector<int> c; for (int i = a; i <= b; ++i) c.push_back(i); return c; };
    std::vector<Cfg> cfgs = {
        {"6x5", {6,6,6,6,6}, rep(5, 1)},
        {"6x10", rep(10, 6), rep(10, 1)},
        {"10x10 cap1", rep(10, 10), rep(10, 1)},
        {"(25,12,12)", {25,12,12}, rep(3, 1)},
        {"10x10 cap2", rep(10, 10), rep(10, 2)},
        {"1..8", seq(1, 8), rep(8, 1)},
        {"1..10", seq(1, 10), rep(10, 1)},
        {"1..12", seq(1, 12), rep(12, 1)},
        {"1..15", seq(1, 15), rep(15, 1)},
        {"1..20", seq(1, 20), rep(20, 1)},
        {"1..25", seq(1, 25), rep(25, 1)},
    };
    std::printf("%-14s %5s %4s %10s %10s\n", "instance", "N", "caps", "cold ms", "warm ms");
    for (const auto& c : cfgs) {
        std::mt19937_64 rng(42);
        ecs::Options opt; opt.caps = c.caps;
        std::vector<double> colds, warms;
        std::vector<int> w;
        for (int r = 0; r < 3; ++r) {
            ecs::resetCaches();
            auto t0 = std::chrono::steady_clock::now();
            w = ecs::exactShuffle(c.counts, opt, rng);
            colds.push_back(msSince(t0));
        }
        std::sort(colds.begin(), colds.end());
        for (int r = 0; r < 3; ++r) {
            auto t0 = std::chrono::steady_clock::now();
            w = ecs::exactShuffle(c.counts, opt, rng);
            warms.push_back(msSince(t0));
        }
        std::sort(warms.begin(), warms.end());
        int N = 0; for (int x : c.counts) N += x;
        int capLabel = 1; for (int x : c.caps) if (x != 1) capLabel = x;
        std::printf("%-14s %5d %4d %10.1f %10.1f\n", c.name, N, capLabel, colds[1], warms[1]);
    }
    return 0;
}
