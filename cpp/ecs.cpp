#include "ecs.hpp"
#include <algorithm>
#include <deque>
#include <utility>

namespace ecs {
namespace {

using Poly = std::vector<BigInt>;

std::map<std::pair<int, int>, Poly> g_tcache;
std::deque<BigInt> g_facts = {BigInt(1)};

const BigInt& factorial(int n) {
    while (int(g_facts.size()) <= n) {
        BigInt next = g_facts.back();
        next.mulSmallInPlace(uint64_t(g_facts.size()));
        g_facts.push_back(std::move(next));
    }
    return g_facts[size_t(n)];
}

// comp[t] = number of compositions of s into t positive parts, each <= r.
Poly compRow(int s, int r) {
    Poly res(s + 1);
    if (s == 0) {
        res[0] = BigInt(1);
        return res;
    }
    if (r >= s) {
        BigInt binom(1);
        for (int t = 1; t <= s; ++t) {
            res[t] = binom;
            if (t < s) {
                binom.mulSmallInPlace(uint64_t(s - t));
                binom = binom.divExactSmall(uint64_t(t));
            }
        }
        return res;
    }
    Poly prev(s + 1), cur(s + 1);
    prev[0] = BigInt(1);
    BigInt window(0);
    for (int t = 1; t <= s; ++t) {
        std::fill(cur.begin(), cur.end(), BigInt(0));
        window = BigInt(0);
        for (int total = 1; total <= s; ++total) {
            window += prev[total - 1];
            if (total - r - 1 >= 0) window -= prev[total - r - 1];
            cur[total] = window;
        }
        res[t] = cur[s];
        prev.swap(cur);
    }
    return res;
}

// S[j] (j=0..n): inclusion-exclusion block weight for a letter with n copies, run cap r.
Poly sPoly(int n, int r) {
    Poly comp = compRow(n, r);
    Poly S(n + 1);
    for (int t = 1; t <= n; ++t) {
        if (comp[t].isZero()) continue;
        BigInt binom(1);  // C(t-1, j-1) at j=1
        for (int j = 1; j <= t; ++j) {
            BigInt term = comp[t] * binom;
            if ((t - j) & 1) S[j] -= term; else S[j] += term;
            if (j < t) {
                binom.mulSmallInPlace(uint64_t(t - j));
                binom = binom.divExactSmall(uint64_t(j));
            }
        }
    }
    return S;
}

// Scaled monic block polynomial: T[j] = S^(n,r)[j] * n!/j!.
const Poly& Tpoly(int n, int r) {
    static const Poly one = {BigInt(1)};
    if (n == 0) return one;
    if (r < 1) r = 1;
    if (r > n) r = n;
    auto key = std::make_pair(n, r);
    auto it = g_tcache.find(key);
    if (it != g_tcache.end()) return it->second;
    Poly S = sPoly(n, r);
    Poly res(n + 1);
    for (int j = 0; j <= n; ++j) {
        if (S[j].isZero()) continue;
        BigInt ratio(1);
        for (int x = j + 1; x <= n; ++x) ratio.mulSmallInPlace(uint64_t(x));
        res[j] = S[j] * ratio;
    }
    auto ins = g_tcache.emplace(key, std::move(res));
    return ins.first->second;
}

Poly conv(const Poly& a, const Poly& b) {
    Poly res(a.size() + b.size() - 1);
    for (size_t i = 0; i < a.size(); ++i) {
        if (a[i].isZero()) continue;
        for (size_t j = 0; j < b.size(); ++j) {
            if (b[j].isZero()) continue;
            addMulS(res[i + j], a[i], b[j]);
        }
    }
    return res;
}

// Exact quotient Q with a = b*Q; b must be monic.
Poly polyDivExactMonic(const Poly& a, const Poly& b) {
    const int db = int(b.size()) - 1;
    if (db < 0 || !(b.back() == BigInt(1))) throw std::logic_error("ecs: divisor is not monic");
    const int dq = int(a.size()) - 1 - db;
    if (dq < 0) throw std::logic_error("ecs: degree of divisor too large");
    Poly R = a;
    Poly Q(dq + 1);
    for (int i = dq; i >= 0; --i) {
        BigInt coef = R[i + db];
        Q[i] = coef;
        if (!coef.isZero()) {
            for (int j = 0; j < db; ++j) {
                if (b[j].isZero()) continue;
                addMulS(R[i + j], coef, b[j], true);
            }
        }
    }
    for (int kk = 0; kk < db; ++kk) {
        if (!R[kk].isZero()) throw std::logic_error("ecs: polynomial division was not exact");
    }
    return Q;
}

}  // namespace

void resetCaches() {
    g_tcache.clear();
    g_facts = {BigInt(1)};
}

BigInt randomBelow(const BigInt& n, std::mt19937_64& rng) {
    if (n.signum() <= 0) throw std::invalid_argument("ecs: randomBelow needs n > 0");
    const size_t bits = n.bitLen();
    const size_t limbs = (bits + 63) / 64;
    const unsigned topBits = unsigned(bits % 64);
    const uint64_t mask = topBits ? ((1ULL << topBits) - 1) : ~0ULL;
    for (;;) {
        BigInt r;
        r.sign = 1;
        r.mag.resize(limbs);
        for (size_t i = 0; i < limbs; ++i) r.mag[i] = rng();
        r.mag[limbs - 1] &= mask;
        r.trimSelf();
        if (cmp(r, n) < 0) return r;
    }
}

BigInt countValid(const std::vector<int>& counts, const std::vector<int>& caps) {
    const int k = int(counts.size());
    std::vector<int> c = caps;
    if (c.empty()) c.assign(k, 1);
    if (int(c.size()) != k) throw std::invalid_argument("ecs: len(caps) != len(counts)");
    int total = 0;
    for (int i = 0; i < k; ++i) {
        if (counts[i] < 0) throw std::invalid_argument("ecs: negative count");
        if (c[i] < 1) throw std::invalid_argument("ecs: cap must be >= 1");
        total += counts[i];
    }
    if (total == 0) return BigInt(1);
    Poly prod = {BigInt(1)};
    BigInt den(1);
    for (int i = 0; i < k; ++i) {
        prod = conv(prod, Tpoly(counts[i], c[i]));
        den *= factorial(counts[i]);
    }
    BigInt num(0);
    for (size_t J = 0; J < prod.size(); ++J) {
        if (!prod[J].isZero()) addMulS(num, prod[J], factorial(int(J)));
    }
    return BigInt::divExact(num, den);
}

bool feasible(const std::vector<int>& counts, const std::vector<int>& caps) {
    return countValid(counts, caps).signum() > 0;
}

// ---------------------------------------------------------------- Sampler

Sampler::Sampler(const std::vector<int>& counts, const Options& opt) {
    const int kk = int(counts.size());
    if (!opt.caps.empty() && int(opt.caps.size()) != kk) throw std::invalid_argument("ecs: len(caps) != len(counts)");
    k = kk;
    for (int i = 0; i < kk; ++i) {
        if (counts[i] < 0) throw std::invalid_argument("ecs: negative count");
        int cp = opt.caps.empty() ? 1 : opt.caps[i];
        if (cp < 1) throw std::invalid_argument("ecs: cap must be >= 1");
        m.push_back(counts[i]);
        r.push_back(cp);
        rem += counts[i];
    }
    if (opt.previous >= 0) {
        if (opt.previous < kk) {
            prev = opt.previous;
        } else {
            int capv = opt.previousCap < 1 ? 1 : opt.previousCap;
            m.push_back(0);
            r.push_back(capv);
            k++;
            prev = opt.previous;
        }
        ell = opt.previousRun > 0 ? opt.previousRun : 1;
    }
}

const Poly& Sampler::hallPoly() const {
    if (hallCache.empty()) {
        Poly h = {BigInt(1)};
        for (int i = 0; i < k; ++i) h = conv(h, Tpoly(m[i], r[i]));
        hallCache = std::move(h);
    }
    return hallCache;
}

const Poly& Sampler::hMinus(int c) const {
    auto it = hminusCache.find(c);
    if (it != hminusCache.end()) return it->second;
    Poly h = polyDivExactMonic(hallPoly(), Tpoly(m[c], r[c]));
    auto ins = hminusCache.emplace(c, std::move(h));
    return ins.first->second;
}

void Sampler::weights(std::vector<BigInt>& w, BigInt& Z) const {
    BigInt prodFact(1);
    for (int x : m) prodFact *= factorial(x);
    // Candidates with the same (count, cap) share the same T polynomial, hence the same
    // H = Q/T, the same V, W(s) and R chain; compute the chain once per signature.
    std::map<std::pair<int, int>, Poly> chainsBySig;
    for (int c = 0; c < k; ++c) {
        const int mc = m[c];
        if (mc == 0) continue;
        auto sig = std::make_pair(mc, r[c]);
        if (chainsBySig.count(sig)) continue;
        const Poly& H = hMinus(c);
        std::vector<BigInt> V(mc + 1);
        for (size_t a = 0; a < H.size(); ++a) {
            if (H[a].isZero()) continue;
            for (int b = 0; b <= mc; ++b) {
                addMulS(V[b], H[a], factorial(int(a) + b));
            }
        }
        BigInt D = BigInt::divExact(prodFact, factorial(mc));
        std::vector<BigInt> Ws(mc + 1);
        for (int s = 0; s <= mc; ++s) {
            const Poly& T = Tpoly(s, r[c]);
            BigInt num(0);
            for (size_t b = 0; b < T.size(); ++b) {
                if (!T[b].isZero()) addMulS(num, T[b], V[b]);
            }
            BigInt den = factorial(s) * D;
            Ws[s] = BigInt::divExact(num, den);
        }
        Poly R(mc + 1);
        R[0] = Ws[0];
        const int rc = r[c];
        for (int sv = 1; sv <= mc; ++sv) {
            BigInt acc = Ws[sv];
            int lo = std::max(0, sv - rc);
            for (int j = lo; j < sv; ++j) acc -= R[j];
            R[sv] = std::move(acc);
        }
        chainsBySig.emplace(sig, std::move(R));
    }
    w.assign(size_t(k), BigInt(0));
    for (int c = 0; c < k; ++c) {
        const int mc = m[c];
        if (mc == 0) continue;
        const Poly& R = chainsBySig.find(std::make_pair(mc, r[c]))->second;
        int runLeft;
        if (prev >= 0 && c == prev) runLeft = r[c] - ell; else runLeft = r[c];
        if (runLeft > 0) {
            int lo = std::max(0, mc - runLeft);
            for (int j = lo; j < mc; ++j) w[c] += R[j];
        }
    }
    Z = BigInt(0);
    for (const auto& x : w) Z += x;
}

int Sampler::chooseAndAdvance(const std::vector<BigInt>& w, const BigInt& Z, const BigInt& u, BigInt& rest) {
    if (Z.signum() <= 0) {
        if (rem == 0) throw std::logic_error("ecs: sampler is exhausted");
        throw Infeasible();
    }
    if (u.signum() < 0 || u >= Z) throw std::logic_error("ecs: rank out of range");
    int chosen = -1;
    rest = u;
    for (int c = 0; c < int(w.size()); ++c) {
        if (rest < w[c]) { chosen = c; break; }
        rest -= w[c];
    }
    if (chosen < 0) throw std::logic_error("ecs: internal error: no category chosen");
    const Poly& hm = hMinus(chosen);
    m[chosen]--;
    Poly newHall = conv(hm, Tpoly(m[chosen], r[chosen]));
    hallCache = std::move(newHall);
    hminusCache.clear();
    rem--;
    if (prev == chosen) ell++; else { prev = chosen; ell = 1; }
    return chosen;
}

int Sampler::next(std::mt19937_64& rng) {
    std::vector<BigInt> w;
    BigInt Z;
    weights(w, Z);
    if (Z.signum() <= 0) {
        if (rem == 0) throw std::logic_error("ecs: sampler is exhausted");
        throw Infeasible();
    }
    BigInt u = randomBelow(Z, rng);
    BigInt rest;
    return chooseAndAdvance(w, Z, u, rest);
}

std::vector<int> Sampler::shuffle(std::mt19937_64& rng) {
    std::vector<int> out;
    out.reserve(size_t(rem));
    while (rem > 0) out.push_back(next(rng));
    return out;
}

std::vector<int> exactShuffle(const std::vector<int>& counts, const Options& opt, std::mt19937_64& rng) {
    Sampler s(counts, opt);
    return s.shuffle(rng);
}

std::vector<int> unrank(const std::vector<int>& counts, const Options& opt, const BigInt& rank) {
    Sampler s(counts, opt);
    std::vector<int> out;
    int total = 0;
    for (int x : counts) total += x;
    out.reserve(size_t(total));
    if (total == 0) {
        if (!rank.isZero()) throw std::invalid_argument("ecs: rank out of range");
        return out;
    }
    BigInt r = rank;
    bool first = true;
    while (true) {
        // run until the sampler is exhausted
        std::vector<BigInt> w;
        BigInt Z;
        s.weights(w, Z);
        if (Z.signum() <= 0) {
            if (first) throw Infeasible();
            break;
        }
        if (first) {
            first = false;
            if (r.signum() < 0 || r >= Z) throw std::invalid_argument("ecs: rank out of range");
        }
        BigInt rest;
        int c = s.chooseAndAdvance(w, Z, r, rest);
        out.push_back(c);
        r = rest;
        // check exhaustion: remaining total is zero when sum(remaining)==0
        int left = 0;
        for (int x : s.remaining()) left += x;
        if (left == 0) break;
    }
    return out;
}

}  // namespace ecs
