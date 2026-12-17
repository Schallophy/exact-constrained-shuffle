"""Exact uniform constrained shuffle (run-capped / Smirnov words with prescribed content).

Reference implementation. Pure integer arithmetic for the sampling weights.

 - W_c(s): #valid words whose c-count is s and other counts are the current remaining ones
 - R_c(s): #valid words whose c-count is s and whose first letter is not c
 - G_c(s) = W_c(s) - R_c(s) = #valid words whose c-count is s and whose first letter is c
   and G_c(s) = sum_{j=1..min(r_c,s)} R_c(s-j), so R_c(s) = W_c(s) - sum_{j=1..min(r_c,s)} R_c(s-j).
 - next-letter weights: c != prev -> G_c(m_c) = sum_{j=1..min(r_c,m_c)} R_c(m_c-j)
                        c == prev -> sum_{j=1..r_c-ell} R_c(m_c-j)   (trailing run cap)
"""
from __future__ import annotations
from math import comb, factorial
from typing import List, Optional, Sequence


def _comp_table(n: int, r: int):
    """comp[t] = # compositions of n into t parts each in [1, r], t=0..n."""
    dp = [[0] * (n + 1) for _ in range(n + 1)]
    dp[0][0] = 1
    for total in range(1, n + 1):
        for parts in range(1, total + 1):
            s = 0
            for x in range(1, min(r, total) + 1):
                s += dp[total - x][parts - 1]
            dp[total][parts] = s
    return dp[n]


_S_CACHE = {}


def S_poly(n: int, r: int) -> List[int]:
    """S[j] (j=0..n): inclusion-exclusion block weight for a letter with n copies, run cap r."""
    key = (n, r)
    if key in _S_CACHE:
        return _S_CACHE[key]
    if n == 0:
        res = [1]
    else:
        comp = _comp_table(n, r)
        S = [0] * (n + 1)
        for t in range(1, n + 1):
            c = comp[t]
            if c == 0:
                continue
            for j in range(1, t + 1):
                term = c * comb(t - 1, j - 1)
                if (t - j) & 1:
                    S[j] -= term
                else:
                    S[j] += term
        res = S
    _S_CACHE[key] = res
    return res


_T_CACHE = {}
_FACT = [factorial(i) for i in range(0, 64)]


def _fact(n: int) -> int:
    while len(_FACT) <= n:
        _FACT.append(_FACT[-1] * len(_FACT))
    return _FACT[n]


def T_poly(n: int, r: int) -> List[int]:
    """Scaled polynomial: T[j] = S^{(n)}[j] * n!/j! (integers); monic. T_poly(0, r) = [1]."""
    key = (n, r)
    if key in _T_CACHE:
        return _T_CACHE[key]
    S = S_poly(n, r)
    fn = _fact(n)
    res = [S[j] * (fn // _fact(j)) for j in range(n + 1)]
    _T_CACHE[key] = res
    return res


def conv(a: Sequence[int], b: Sequence[int]) -> List[int]:
    res = [0] * (len(a) + len(b) - 1)
    for i, ai in enumerate(a):
        if ai:
            for j, bj in enumerate(b):
                if bj:
                    res[i + j] += ai * bj
    return res


def poly_div_exact_monic(A: Sequence[int], B: Sequence[int]) -> List[int]:
    """Exact quotient Q with A = B * Q; B must be monic (B[-1] == 1)."""
    db = len(B) - 1
    dq = len(A) - 1 - db
    assert dq >= 0 and B[-1] == 1
    R = list(A)
    Q = [0] * (dq + 1)
    for i in range(dq, -1, -1):
        coef = R[i + db]
        Q[i] = coef
        if coef:
            for j in range(db):
                if B[j]:
                    R[i + j] -= coef * B[j]
    if __debug__:
        for k in range(db):
            assert R[k] == 0, "inexact division"
    return Q


def count_valid(counts: Sequence[int], caps: Optional[Sequence[int]] = None) -> int:
    """Number of words with content counts and per-letter run caps."""
    k = len(counts)
    if caps is None:
        caps = [1] * k
    if sum(counts) == 0:
        return 1
    prod = [1]
    den = 1
    for n, r in zip(counts, caps):
        prod = conv(prod, T_poly(n, r))
        den *= _fact(n)
    num = sum(c * _fact(J) for J, c in enumerate(prod) if c)
    assert num % den == 0, (num, den)
    return num // den


class ExactConstrainedShuffle:
    """Sequential sampler. counts = category multiplicities; caps = max run lengths."""

    def __init__(self, counts, caps=None, previous=None, previous_run=0, previous_cap=1):
        self.m = list(counts)
        self.k = len(counts)
        self.r = list(caps) if caps is not None else [1] * self.k
        self.prev = previous
        if previous is not None and not (0 <= previous < self.k):
            self.r.append(previous_cap)
            self.m.append(0)
            self.k += 1
        if previous is None:
            self.ell = 0
        else:
            self.ell = previous_run if previous_run > 0 else 1
        self._Hall = None
        self._Hminus = {}

    def _hall(self):
        if self._Hall is None:
            H = [1]
            for i in range(self.k):
                H = conv(H, T_poly(self.m[i], self.r[i]))
            self._Hall = H
        return self._Hall

    def _get_Hminus(self, c):
        if c not in self._Hminus:
            self._Hminus[c] = poly_div_exact_monic(self._hall(), T_poly(self.m[c], self.r[c]))
        return self._Hminus[c]

    def weights(self):
        """Return (weights, Z) for the next category given the current state (pure query)."""
        m, r, k = self.m, self.r, self.k
        prod_fact = 1
        for x in m:
            prod_fact *= _fact(x)
        # Candidates with the same (count, cap) share the same T polynomial, hence the same
        # H = Q / T, the same V, W(s) and R chain; compute the chain once per signature.
        chain_by_sig = {}
        W = [None] * k
        for c in range(k):
            mc = m[c]
            if mc == 0:
                continue
            sig = (mc, r[c])
            R = chain_by_sig.get(sig)
            if R is None:
                H = self._get_Hminus(c)
                # V[b] = sum_a H[a] * (a+b)!  for b = 0..mc
                V = [0] * (mc + 1)
                for a, ha in enumerate(H):
                    if ha:
                        for b in range(mc + 1):
                            V[b] += ha * _fact(a + b)
                D = prod_fact // _fact(mc)
                Ws = []
                for s in range(mc + 1):
                    T = T_poly(s, r[c])
                    num = 0
                    for b, tb in enumerate(T):
                        if tb:
                            num += tb * V[b]
                    den = _fact(s) * D
                    if __debug__:
                        assert num % den == 0, "non-integer W"
                    Ws.append(num // den)
                R = [0] * (mc + 1)
                R[0] = Ws[0]
                rc = r[c]
                for s in range(1, mc + 1):
                    R[s] = Ws[s] - sum(R[max(0, s - rc):s])
                chain_by_sig[sig] = R
            W[c] = R
        weights = [0] * k
        for c in range(k):
            mc = m[c]
            if mc == 0:
                continue
            R = W[c]
            if self.prev is not None and c == self.prev:
                run_left = r[c] - self.ell
                if run_left > 0:
                    weights[c] = sum(R[max(0, mc - run_left):mc])
            else:
                weights[c] = sum(R[max(0, mc - r[c]):mc])
        return weights, sum(weights)

    def _advance(self, c):
        # --- update state incrementally: Hall_new = Hminus[c] * P_c^{new} ---
        Hm = self._get_Hminus(c)
        oldP = T_poly(self.m[c], self.r[c])
        self.m[c] -= 1
        newP = T_poly(self.m[c], self.r[c])
        self._Hall = conv(Hm, newP) if (oldP is not newP) else self._hall()
        self._Hminus = {}
        if self.prev is not None and c == self.prev:
            self.ell += 1
        else:
            self.prev = c
            self.ell = 1
        return c

    def next_category(self, rng):
        weights, Z = self.weights()
        if Z <= 0:
            raise ValueError("no valid completion from this state (infeasible instance or bad prefix)")
        u = rng.randrange(Z)
        acc = 0
        c = 0
        for c, w in enumerate(weights):
            acc += w
            if u < acc:
                break
        return self._advance(c)

    def run(self, rng):
        out = []
        while sum(self.m) > 0:
            out.append(self.next_category(rng))
        return out


def exact_shuffle(counts, caps=None, previous=None, previous_run=0, previous_cap=1, rng=None):
    import random
    if rng is None:
        rng = random.Random()
    if count_valid(counts, caps if caps is not None else [1] * len(counts)) == 0:
        raise ValueError("infeasible: no valid arrangement exists")
    return ExactConstrainedShuffle(counts, caps, previous, previous_run, previous_cap).run(rng)


def unrank(counts, caps=None, rank=0, previous=None, previous_run=0, previous_cap=1):
    """Return the valid word with the given lexicographic rank (0 <= rank < A(n))."""
    caps_eff = list(caps) if caps is not None else [1] * len(counts)
    if rank < 0 or rank >= count_valid(counts, caps_eff):
        raise ValueError("rank out of range")
    s = ExactConstrainedShuffle(counts, caps, previous, previous_run, previous_cap)
    out = []
    first = True
    while sum(s.m) > 0:
        weights, z = s.weights()
        if first:
            first = False
            if z <= 0:
                raise ValueError("infeasible: no valid arrangement exists")
        chosen = -1
        for c, w in enumerate(weights):
            if rank < w:
                chosen = c
                break
            rank -= w
        if chosen < 0:
            raise ValueError("rank out of range")
        out.append(chosen)
        s._advance(chosen)
    return out


def assign_tracks(word, tracks, rng=None):
    """Fill a sampled category word with concrete items (uniform permutation within each category)."""
    import random
    if rng is None:
        rng = random.Random()
    pools = [list(t) for t in tracks]
    for p in pools:
        rng.shuffle(p)
    used = [0] * len(pools)
    out = []
    for c in word:
        if c >= len(pools) or used[c] >= len(pools[c]):
            raise ValueError("category used more often than it has tracks")
        out.append(pools[c][used[c]])
        used[c] += 1
    return out


if __name__ == "__main__":
    import random, time
    rng = random.Random(1)
    print(count_valid([2, 1, 1]))
    for cfg in [([6]*5, None), ([6]*10, None)]:
        t = time.perf_counter()
        w = exact_shuffle(cfg[0], cfg[1], rng=rng)
        print(len(w), round(time.perf_counter() - t, 3), w[:12])
