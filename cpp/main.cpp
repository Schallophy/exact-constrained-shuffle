// Command ecs: CLI around the C++ Exact Constrained Shuffle library.
#include "ecs.hpp"
#include <cstdio>
#include <cstring>
#include <iostream>
#include <random>
#include <sstream>
#include <string>

static std::vector<int> parseList(const std::string& s) {
    std::vector<int> out;
    std::stringstream ss(s);
    std::string item;
    while (std::getline(ss, item, ',')) {
        if (item.empty()) throw std::invalid_argument("empty list item");
        size_t pos = 0;
        long v = std::stol(item, &pos);
        if (pos != item.size() || v < 0) throw std::invalid_argument("bad integer: " + item);
        out.push_back(int(v));
    }
    if (out.empty()) throw std::invalid_argument("empty list");
    return out;
}

static void printWord(const std::vector<int>& w) {
    for (size_t i = 0; i < w.size(); ++i) {
        if (i) std::cout << ' ';
        std::cout << w[i];
    }
    std::cout << '\n';
}

int main(int argc, char** argv) {
    if (argc < 2) {
        std::fprintf(stderr, "usage: ecs <count|shuffle|weights|unrank> --counts c1,c2,... [flags]\n");
        return 2;
    }
    std::string cmd = argv[1];
    std::string countsStr, capsStr, rankStr;
    int prev = -1, run = 0, prevCap = 1;
    long long seed = -1;
    bool haveSeed = false;
    for (int i = 2; i < argc; ++i) {
        std::string a = argv[i];
        auto next = [&](const char* name) -> std::string {
            if (i + 1 >= argc) { std::fprintf(stderr, "ecs: missing value for %s\n", name); std::exit(2); }
            return argv[++i];
        };
        try {
            if (a == "--counts") countsStr = next("--counts");
            else if (a == "--caps") capsStr = next("--caps");
            else if (a == "--prev") prev = std::stoi(next("--prev"));
            else if (a == "--run") run = std::stoi(next("--run"));
            else if (a == "--prev-cap") prevCap = std::stoi(next("--prev-cap"));
            else if (a == "--seed") { seed = std::stoll(next("--seed")); haveSeed = true; }
            else if (a == "--rank") rankStr = next("--rank");
            else { std::fprintf(stderr, "ecs: unknown flag %s\n", a.c_str()); return 2; }
        } catch (const std::exception& e) {
            std::fprintf(stderr, "ecs: bad flag value: %s\n", e.what());
            return 2;
        }
    }
    std::vector<int> counts;
    try {
        counts = parseList(countsStr);
    } catch (const std::exception& e) {
        std::fprintf(stderr, "ecs: invalid --counts: %s\n", e.what());
        return 2;
    }
    ecs::Options opt;
    if (!capsStr.empty()) opt.caps = parseList(capsStr);
    opt.previous = prev;
    opt.previousRun = run;
    opt.previousCap = prevCap;
    try {
        if (cmd == "count") {
            std::cout << ecs::countValid(counts, opt.caps).toString() << '\n';
        } else if (cmd == "weights") {
            ecs::Sampler s(counts, opt);
            std::vector<BigInt> w; BigInt Z;
            s.weights(w, Z);
            for (size_t i = 0; i < w.size(); ++i) {
                if (i) std::cout << ' ';
                std::cout << w[i].toString();
            }
            std::cout << '\n';
        } else if (cmd == "shuffle") {
            std::mt19937_64 rng;
            if (haveSeed && seed >= 0) rng.seed(uint64_t(seed));
            else {
                std::random_device rd;
                std::seed_seq sq{rd(), rd(), rd(), rd()};
                rng.seed(sq);
            }
            ecs::Sampler s(counts, opt);
            printWord(s.shuffle(rng));
        } else if (cmd == "unrank") {
            BigInt rank = BigInt::fromString(rankStr);
            printWord(ecs::unrank(counts, opt, rank));
        } else {
            std::fprintf(stderr, "ecs: unknown command %s\n", cmd.c_str());
            return 2;
        }
    } catch (const std::exception& e) {
        std::fprintf(stderr, "ecs: %s\n", e.what());
        return 1;
    }
    return 0;
}
