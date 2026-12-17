// Exact Constrained Shuffle (ECS) in C++20. No third-party dependencies.
#pragma once
#include "bigint.hpp"
#include <map>
#include <random>
#include <stdexcept>
#include <string>
#include <vector>

namespace ecs {

struct Infeasible : std::runtime_error {
    Infeasible() : std::runtime_error("ecs: infeasible constraints (no valid arrangement exists)") {}
};

struct Options {
    std::vector<int> caps;  // empty => all 1
    int previous = -1;      // -1 => no prefix
    int previousRun = 0;    // trailing run length of previous; 0 is treated as 1 when previous >= 0
    int previousCap = 1;    // cap of previous when previous is not one of the categories
};

// Number of valid words with the given content and per-category run caps (empty caps => all 1).
BigInt countValid(const std::vector<int>& counts, const std::vector<int>& caps = {});
std::vector<int> unrank(const std::vector<int>& counts, const Options& opt, const BigInt& rank);
bool feasible(const std::vector<int>& counts, const std::vector<int>& caps = {});

// Uniform random BigInt in [0, n).
BigInt randomBelow(const BigInt& n, std::mt19937_64& rng);

class Sampler {
public:
    explicit Sampler(const std::vector<int>& counts, const Options& opt = Options());

    // Exact completion count per candidate next category; Z = sum. Does not change the state.
    void weights(std::vector<BigInt>& w, BigInt& Z) const;

    int next(std::mt19937_64& rng);
    std::vector<int> shuffle(std::mt19937_64& rng);
    std::vector<int> remaining() const { return m; }

private:
    friend std::vector<int> unrank(const std::vector<int>& counts, const Options& opt, const BigInt& rank);
    using Poly = std::vector<BigInt>;
    const Poly& hallPoly() const;
    const Poly& hMinus(int c) const;
    int chooseAndAdvance(const std::vector<BigInt>& w, const BigInt& Z, const BigInt& u, BigInt& rest);

    std::vector<int> m, r;
    int k = 0, prev = -1, ell = 0, rem = 0;
    mutable std::vector<BigInt> hallCache;
    mutable std::map<int, std::vector<BigInt>> hminusCache;
};

std::vector<int> exactShuffle(const std::vector<int>& counts, const Options& opt, std::mt19937_64& rng);
std::vector<int> unrank(const std::vector<int>& counts, const Options& opt, const BigInt& rank);

template <class T>
std::vector<T> assignTracks(const std::vector<int>& word, const std::vector<std::vector<T>>& tracks, std::mt19937_64& rng) {
    std::vector<std::vector<T>> pools = tracks;
    for (auto& p : pools) std::shuffle(p.begin(), p.end(), rng);
    std::vector<size_t> used(pools.size(), 0);
    std::vector<T> out;
    out.reserve(word.size());
    for (int c : word) {
        if (c < 0 || c >= int(pools.size())) throw std::out_of_range("ecs: category out of range");
        if (used[c] >= pools[c].size()) throw std::runtime_error("ecs: category used more often than it has tracks");
        out.push_back(pools[c][used[c]++]);
    }
    return out;
}

void resetCaches();

}  // namespace ecs
