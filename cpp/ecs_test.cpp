// Tests for the C++ Exact Constrained Shuffle: same suite as the Go/Python versions.
#include "ecs.hpp"
#include <algorithm>
#include <cmath>
#include <functional>
#include <cstdio>
#include <cstdlib>
#include <map>
#include <set>
#include <string>

static int g_checks = 0;
#define CHECK(cond, ...) do { ++g_checks; if (!(cond)) { std::printf("FAIL %s:%d: ", __FILE__, __LINE__); std::printf(__VA_ARGS__); std::printf("\n"); std::exit(1); } } while (0)

static std::vector<std::vector<int>> bruteWords(const std::vector<int>& counts, const std::vector<int>& caps) {
    const int k = int(counts.size());
    std::vector<int> rem = counts, cur;
    std::vector<std::vector<int>> res;
    std::function<void(int, int)> rec = [&](int prev, int run) {
        int left = 0;
        for (int x : rem) left += x;
        if (left == 0) { res.push_back(cur); return; }
        for (int c = 0; c < k; ++c) {
            if (rem[c] == 0) continue;
            if (c == prev && run >= caps[c]) continue;
            rem[c]--; cur.push_back(c);
            if (c == prev) rec(c, run + 1); else rec(c, 1);
            cur.pop_back(); rem[c]++;
        }
    };
    rec(-1, 0);
    return res;
}

static std::string wordKey(const std::vector<int>& w) {
    std::string s;
    for (int x : w) s.push_back(char('a' + x));
    return s;
}

static bool seqValid(const std::vector<int>& seq, const std::vector<int>& caps) {
    int run = 0, last = -1;
    for (int x : seq) {
        if (x == last) run++; else { last = x; run = 1; }
        if (run > caps[size_t(x)]) return false;
    }
    return true;
}

static void genContentsRec(int k, int N, std::vector<int>& cur, std::vector<std::vector<int>>& out) {
    if (k == 1) { cur.push_back(N); out.push_back(cur); cur.pop_back(); return; }
    for (int first = 0; first <= N; ++first) {
        cur.push_back(first);
        genContentsRec(k - 1, N - first, cur, out);
        cur.pop_back();
    }
}
static std::vector<std::vector<int>> genContents(int k, int N) {
    std::vector<std::vector<int>> out; std::vector<int> cur;
    genContentsRec(k, N, cur, out);
    return out;
}

static void testCountMatchesBruteForce() {
    int checked = 0;
    for (int k = 2; k <= 4; ++k) {
        for (int N = 0; N <= 7; ++N) {
            if (k == 4 && N > 6) continue;
            for (const auto& counts : genContents(k, N)) {
                for (int mask = 0; mask < (1 << k); ++mask) {
                    std::vector<int> caps(k);
                    for (int i = 0; i < k; ++i) caps[i] = (mask >> i & 1) ? 2 : 1;
                    auto bf = bruteWords(counts, caps);
                    BigInt cv = ecs::countValid(counts, caps);
                    CHECK(cv == BigInt(int64_t(bf.size())), "count mismatch counts=[%d..] got %s want %zu", k, cv.toString().c_str(), bf.size());
                    bool crit = true;
                    for (int i = 0; i < k; ++i) if (counts[i] > caps[i] * (N - counts[i] + 1)) crit = false;
                    CHECK((cv.signum() > 0) == crit, "feasibility mismatch");
                    checked++;
                }
            }
        }
    }
    std::printf("count test: %d (counts,caps) cases match brute force; feasibility criterion holds\n", checked);
}

static void testWeightsMatchBruteForce() {
    struct Case { std::vector<int> counts, caps; };
    std::vector<Case> cases = {
        {{2,1,1},{1,1,1}}, {{2,2,1},{1,1,1}}, {{3,1,1},{1,1,1}}, {{2,2,2},{1,1,1}},
        {{3,2,1},{1,1,1}}, {{2,2,1,1},{1,1,1,1}}, {{2,2,2},{2,2,2}}, {{3,1,2},{2,1,2}},
        {{1,1,1},{2,2,2}}, {{4,2,2},{2,2,2}},
    };
    int statesChecked = 0, pairsChecked = 0;
    for (const auto& cs : cases) {
        const auto& counts = cs.counts; const auto& caps = cs.caps;
        const int k = int(counts.size());
        auto words = bruteWords(counts, caps);
        using St = std::pair<std::vector<int>, std::pair<int,int>>; // m, (prev, ell)
        std::map<St, bool> states;
        auto add = [&](const std::vector<int>& m, int prev, int ell) { states[St(m, {prev, ell})] = true; };
        add(counts, -1, 0);
        for (const auto& w : words) {
            std::vector<int> rem = counts; int run = 0, prev = -1;
            for (int c : w) { rem[c]--; if (c == prev) run++; else { prev = c; run = 1; } add(rem, prev, run); }
        }
        for (int p = 0; p < k; ++p) add(counts, p, 1);
        for (const auto& kv : states) {
            const auto& m = kv.first.first; int prev = kv.first.second.first, ell = kv.first.second.second;
            ecs::Options opt; opt.caps = caps;
            if (prev >= 0) { opt.previous = prev; opt.previousRun = ell; }
            ecs::Sampler s(m, opt);
            std::vector<BigInt> w; BigInt Z;
            s.weights(w, Z);
            std::vector<int> prefix;
            if (prev >= 0) for (int i = 0; i < ell; ++i) prefix.push_back(prev);
            auto bf = bruteWords(m, caps);
            BigInt sum(0);
            for (int c = 0; c < k; ++c) {
                int64_t cnt = 0;
                for (const auto& x : bf) {
                    if (!x.empty() && x[0] == c) {
                        std::vector<int> seq = prefix; seq.insert(seq.end(), x.begin(), x.end());
                        if (seqValid(seq, caps)) cnt++;
                    }
                }
                CHECK(w[c] == BigInt(cnt), "weight mismatch m=[%d..] prev=%d ell=%d c=%d got %s want %lld", m[0], prev, ell, c, w[c].toString().c_str(), (long long)cnt);
                sum += w[c]; pairsChecked++;
            }
            CHECK(Z == sum, "Z mismatch");
            statesChecked++;
        }
    }
    std::printf("weight test: %d states, %d (state,candidate) pairs match brute force completions\n", statesChecked, pairsChecked);
}

static void chi2Check(const char* label, const std::map<std::string,int>& freq, const std::vector<std::string>& allowed, int trials) {
    double exp = double(trials) / double(allowed.size());
    std::set<std::string> aset(allowed.begin(), allowed.end());
    double chi2 = 0;
    for (const auto& w : allowed) {
        auto it = freq.find(w);
        double f = it == freq.end() ? 0.0 : double(it->second);
        chi2 += (f - exp) * (f - exp) / exp;
    }
    for (const auto& kv : freq) CHECK(aset.count(kv.first) == 1, "%s: sampled word not allowed", label);
    double df = double(allowed.size() - 1);
    double thr = df + 4.5 * std::sqrt(2 * df) + 20;
    std::printf("%s: allowed=%zu trials=%d chi2=%.1f df=%.0f (threshold~%.0f)\n", label, allowed.size(), trials, chi2, df, thr);
    CHECK(chi2 < thr, "%s: chi2=%.1f exceeds %.1f", label, chi2, thr);
}

static void testUniformity() {
    std::mt19937_64 rng(12345);
    struct TC { std::vector<int> counts, caps; int trials; };
    std::vector<TC> cases = {
        {{2,2,1},{1,1,1},20000}, {{3,1,1},{1,1,1},12000}, {{2,2,2},{1,1,1},30000},
        {{2,2,1,1},{1,1,1,1},40000}, {{3,2,1},{2,2,1},25000}, {{3,3},{2,2},20000},
        {{7,3,3},{1,1,1},20000}, {{1,2,3},{1,1,1},20000},
    };
    for (const auto& c : cases) {
        auto bf = bruteWords(c.counts, c.caps);
        std::vector<std::string> allowed;
        for (const auto& w : bf) allowed.push_back(wordKey(w));
        std::map<std::string,int> freq;
        for (int i = 0; i < c.trials; ++i) {
            ecs::Options opt; opt.caps = c.caps;
            auto w = ecs::exactShuffle(c.counts, opt, rng);
            freq[wordKey(w)]++;
        }
        char label[160];
        std::snprintf(label, sizeof label, "uniformity k=%zu", c.counts.size());
        chi2Check(label, freq, allowed, c.trials);
    }
}

static void testContinuation() {
    std::mt19937_64 rng(7);
    const int trials = 20000;
    {
        std::vector<int> counts{2,2,1}, caps{1,1,1};
        auto bf = bruteWords(counts, caps);
        std::vector<std::string> allowed;
        for (const auto& w : bf) if (w[0] != 0) allowed.push_back(wordKey(w));
        std::map<std::string,int> freq;
        for (int i = 0; i < trials; ++i) {
            ecs::Options opt; opt.caps = caps; opt.previous = 0;
            auto w = ecs::exactShuffle(counts, opt, rng);
            CHECK(w[0] != 0, "first equals previous with cap 1");
            freq[wordKey(w)]++;
        }
        chi2Check("continuation r=1 prev=0", freq, allowed, trials);
    }
    for (int ell : {1, 2}) {
        std::vector<int> counts{3,2,1}, caps{2,2,1};
        auto bf = bruteWords(counts, caps);
        std::vector<std::string> allowed;
        for (const auto& w : bf) {
            std::vector<int> seq(ell, 0); seq.insert(seq.end(), w.begin(), w.end());
            if (seqValid(seq, caps)) allowed.push_back(wordKey(w));
        }
        std::map<std::string,int> freq;
        for (int i = 0; i < trials; ++i) {
            ecs::Options opt; opt.caps = caps; opt.previous = 0; opt.previousRun = ell;
            auto w = ecs::exactShuffle(counts, opt, rng);
            std::vector<int> seq(ell, 0); seq.insert(seq.end(), w.begin(), w.end());
            CHECK(seqValid(seq, caps), "continuation sample invalid");
            freq[wordKey(w)]++;
        }
        char label[64]; std::snprintf(label, sizeof label, "continuation cap=2 ell=%d", ell);
        chi2Check(label, freq, allowed, trials);
    }
}

static void testBoundaryAndDistinct() {
    std::mt19937_64 rng(5);
    BigInt a = ecs::countValid({25,12,12});
    CHECK(a == BigInt(2704156), "(25,12,12) count = %s", a.toString().c_str());
    for (int i = 0; i < 100; ++i) {
        auto w = ecs::exactShuffle({25,12,12}, ecs::Options{}, rng);
        for (int j = 0; j < 25; ++j) CHECK(w[2*j] == 0, "not alternating");
        for (int j = 0; j < 24; ++j) CHECK(w[2*j+1] != 0, "not alternating");
    }
    auto w = ecs::exactShuffle({1,2,3,4}, ecs::Options{}, rng);
    CHECK(seqValid(w, {1,1,1,1}), "invalid word");
    std::map<int,int> seen;
    for (int c : w) seen[c]++;
    for (int c = 0; c < 4; ++c) CHECK(seen[c] == c + 1, "content mismatch");
    bool threw = false;
    try { ecs::exactShuffle({3,1}, ecs::Options{}, rng); } catch (const ecs::Infeasible&) { threw = true; }
    CHECK(threw, "infeasible (3,1) did not throw Infeasible");
    CHECK(ecs::countValid({5,1}, {2,2}).isZero(), "(5,1) cap2 should be 0");
    CHECK(ecs::countValid({4,1}, {2,2}) == BigInt(1), "(4,1) cap2 should be 1");
}

static void testUnrankEnumeratesExactly() {
    struct TC { std::vector<int> counts, caps; };
    std::vector<TC> cases = {
        {{2,2,1},{1,1,1}}, {{2,2,1,1},{1,1,1,1}}, {{3,2,1},{2,2,1}}, {{1,2,3},{1,1,1}},
    };
    for (const auto& c : cases) {
        auto bf = bruteWords(c.counts, c.caps);
        std::vector<std::string> want;
        for (const auto& w : bf) want.push_back(wordKey(w));
        std::sort(want.begin(), want.end());
        int64_t A = int64_t(bf.size());
        CHECK(ecs::countValid(c.counts, c.caps) == BigInt(A), "count mismatch");
        std::vector<std::string> got;
        ecs::Options opt; opt.caps = c.caps;
        for (int64_t r = 0; r < A; ++r) got.push_back(wordKey(ecs::unrank(c.counts, opt, BigInt(r))));
        CHECK(got == want, "unrank order mismatch");
        bool threw = false;
        try { ecs::unrank(c.counts, opt, BigInt(A)); } catch (const std::invalid_argument&) { threw = true; }
        CHECK(threw, "unrank with rank == A should throw");
    }
}

static void testUnrankWithContinuation() {
    std::vector<int> counts{3,2,1}, caps{2,2,1};
    ecs::Options opt; opt.caps = caps; opt.previous = 0; opt.previousRun = 2;
    ecs::Sampler s(counts, opt);
    std::vector<BigInt> w; BigInt Z;
    s.weights(w, Z);
    int64_t lim = std::min<int64_t>(Z.toString().size() < 3 ? 0 : 200, 200);
    (void)lim;
    std::set<std::string> seen;
    for (int64_t r = 0; r < 200 && BigInt(r) < Z; ++r) {
        auto word = ecs::unrank(counts, opt, BigInt(r));
        std::vector<int> seq{0, 0}; seq.insert(seq.end(), word.begin(), word.end());
        CHECK(seqValid(seq, caps), "unranked word violates continuation");
        std::string k = wordKey(word);
        CHECK(seen.insert(k).second, "duplicate word from unrank");
    }
}

static void testAssignTracks() {
    std::mt19937_64 rng(99);
    std::vector<std::vector<std::string>> tracks = {{"a1","a2"},{"b1","b2"},{"c1"}};
    std::map<std::string,int> cat = {{"a1",0},{"a2",0},{"b1",1},{"b2",1},{"c1",2}};
    for (int i = 0; i < 200; ++i) {
        auto w = ecs::exactShuffle({2,2,1}, ecs::Options{}, rng);
        auto out = ecs::assignTracks(w, tracks, rng);
        CHECK(out.size() == 5, "len");
        std::set<std::string> seen;
        for (size_t j = 0; j < out.size(); ++j) {
            CHECK(seen.insert(out[j]).second, "duplicate track");
            if (j > 0) CHECK(cat[out[j-1]] != cat[out[j]], "adjacent same artist");
        }
    }
}

static void testLargeInstancesValid() {
    std::mt19937_64 rng(2024);
    struct TC { std::vector<int> counts, caps; };
    std::vector<TC> cases = {
        {{10,10,10,10,10,10,10,10,10,10},{1,1,1,1,1,1,1,1,1,1}},
        {{10,10,10,10,10,10,10,10,10,10},{2,2,2,2,2,2,2,2,2,2}},
        {{1,2,3,4,5,6,7,8,9,10,11,12,13,14,15},{1,1,1,1,1,1,1,1,1,1,1,1,1,1,1}},
        {{4,3,2,5,1,6,2},{2,1,2,1,2,1,2}},
    };
    for (const auto& c : cases) {
        CHECK(ecs::countValid(c.counts, c.caps).signum() > 0, "count failed");
        for (int rep = 0; rep < 5; ++rep) {
            ecs::Options opt; opt.caps = c.caps;
            auto w = ecs::exactShuffle(c.counts, opt, rng);
            CHECK(seqValid(w, c.caps), "invalid word");
            std::map<int,int> cnt;
            for (int x : w) cnt[x]++;
            for (size_t i = 0; i < c.counts.size(); ++i) CHECK(cnt[int(i)] == c.counts[i], "content mismatch");
        }
    }
}

int main() {
    testCountMatchesBruteForce();
    testWeightsMatchBruteForce();
    testUniformity();
    testContinuation();
    testBoundaryAndDistinct();
    testUnrankEnumeratesExactly();
    testUnrankWithContinuation();
    testAssignTracks();
    testLargeInstancesValid();
    std::printf("ALL TESTS PASSED (%d checks)\n", g_checks);
    return 0;
}
