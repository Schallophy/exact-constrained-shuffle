// Package ecs implements the Exact Constrained Shuffle (ECS):
// exact uniform sampling of run-capped multiset permutations with prescribed content.
//
// The package keeps all sampling weights as exact integers (math/big); there is no
// floating point anywhere in the decision path.
//
// Note: the package-level polynomial caches are not safe for concurrent use.
package ecs

import (
	crand "crypto/rand"
	"errors"
	"fmt"
	"math/big"
	"math/rand"
)

// ErrInfeasible is returned when no arrangement satisfies the constraints.
var ErrInfeasible = errors.New("ecs: infeasible constraints (no valid arrangement exists)")

// ---------------------------------------------------------------- caches

var (
	sCache = map[[2]int][]*big.Int{}
	tCache = map[[2]int][]*big.Int{}
	facts  = []*big.Int{big.NewInt(1)}
)

func factorial(n int) *big.Int {
	for len(facts) <= n {
		facts = append(facts, new(big.Int).Mul(facts[len(facts)-1], big.NewInt(int64(len(facts)))))
	}
	return facts[n]
}

func one() *big.Int { return big.NewInt(1) }

// ResetCaches clears the package-level polynomial and factorial caches.
// It is meant for cold-start measurements and tests.
func ResetCaches() {
	sCache = map[[2]int][]*big.Int{}
	tCache = map[[2]int][]*big.Int{}
	facts = []*big.Int{big.NewInt(1)}
}

// ---------------------------------------------------------------- per-letter polynomials

// compRow returns comp[t] = number of compositions of s into t positive parts, each <= r, t=0..s.
func compRow(s, r int) []*big.Int {
	res := make([]*big.Int, s+1)
	for i := range res {
		res[i] = new(big.Int)
	}
	if s == 0 {
		res[0].SetInt64(1)
		return res
	}
	if r >= s {
		for t := 1; t <= s; t++ {
			res[t].Binomial(int64(s-1), int64(t-1))
		}
		return res
	}
	prev := make([]*big.Int, s+1)
	for i := range prev {
		prev[i] = new(big.Int)
	}
	prev[0].SetInt64(1)
	window := new(big.Int)
	for t := 1; t <= s; t++ {
		cur := make([]*big.Int, s+1)
		for i := range cur {
			cur[i] = new(big.Int)
		}
		window.SetInt64(0)
		for total := 1; total <= s; total++ {
			window.Add(window, prev[total-1])
			if total-r-1 >= 0 {
				window.Sub(window, prev[total-r-1])
			}
			cur[total].Set(window)
		}
		res[t].Set(cur[s])
		prev = cur
	}
	return res
}

// sPoly returns S[j] (j=0..n): inclusion-exclusion block weight for a letter with n copies, run cap r.
func sPoly(n, r int) []*big.Int {
	key := [2]int{n, r}
	if p, ok := sCache[key]; ok {
		return p
	}
	if n == 0 {
		p := []*big.Int{one()}
		sCache[key] = p
		return p
	}
	comp := compRow(n, r)
	S := make([]*big.Int, n+1)
	for j := range S {
		S[j] = new(big.Int)
	}
	var binom, term big.Int
	for t := 1; t <= n; t++ {
		if comp[t].Sign() == 0 {
			continue
		}
		for j := 1; j <= t; j++ {
			binom.Binomial(int64(t-1), int64(j-1))
			term.Mul(comp[t], &binom)
			if (t-j)&1 == 1 {
				S[j].Sub(S[j], &term)
			} else {
				S[j].Add(S[j], &term)
			}
		}
	}
	sCache[key] = S
	return S
}

// Tpoly returns the scaled monic block polynomial T^(n,r): T[j] = S^(n,r)[j] * n!/j!.
// The returned slice is shared and read-only.
func Tpoly(n, r int) []*big.Int {
	if r < 1 {
		r = 1
	}
	if n > 0 && r > n {
		r = n
	}
	if n == 0 {
		return []*big.Int{one()}
	}
	key := [2]int{n, r}
	if p, ok := tCache[key]; ok {
		return p
	}
	S := sPoly(n, r)
	fn := factorial(n)
	res := make([]*big.Int, n+1)
	for j := 0; j <= n; j++ {
		res[j] = new(big.Int)
		if S[j].Sign() != 0 {
			res[j].Mul(S[j], new(big.Int).Quo(fn, factorial(j)))
		}
	}
	tCache[key] = res
	return res
}

// ---------------------------------------------------------------- polynomial helpers

// Conv multiplies two polynomials with big.Int coefficients.
func conv(a, b []*big.Int) []*big.Int {
	res := make([]*big.Int, len(a)+len(b)-1)
	for i := range res {
		res[i] = new(big.Int)
	}
	var tmp big.Int
	for i, ai := range a {
		if ai.Sign() == 0 {
			continue
		}
		for j, bj := range b {
			if bj.Sign() == 0 {
				continue
			}
			tmp.Mul(ai, bj)
			res[i+j].Add(res[i+j], &tmp)
		}
	}
	return res
}

// polyDivExactMonic returns Q with a = b*Q. b must be monic (highest coefficient 1).
func polyDivExactMonic(a, b []*big.Int) ([]*big.Int, error) {
	db := len(b) - 1
	if db < 0 || b[db].Cmp(one()) != 0 {
		return nil, errors.New("ecs: divisor is not monic")
	}
	dq := len(a) - 1 - db
	if dq < 0 {
		return nil, errors.New("ecs: degree of divisor too large")
	}
	R := make([]*big.Int, len(a))
	for i := range R {
		R[i] = new(big.Int).Set(a[i])
	}
	Q := make([]*big.Int, dq+1)
	var tmp big.Int
	for i := dq; i >= 0; i-- {
		coef := new(big.Int).Set(R[i+db])
		Q[i] = coef
		if coef.Sign() != 0 {
			for j := 0; j < db; j++ {
				if b[j].Sign() == 0 {
					continue
				}
				tmp.Mul(coef, b[j])
				R[i+j].Sub(R[i+j], &tmp)
			}
		}
	}
	for k := 0; k < db; k++ {
		if R[k].Sign() != 0 {
			return nil, errors.New("ecs: polynomial division was not exact")
		}
	}
	return Q, nil
}

// ---------------------------------------------------------------- counting oracle

// CountValid returns A(n): the number of run-capped words with the given content.
// caps == nil means "no two adjacent from the same category" (all caps = 1).
func CountValid(counts, caps []int) (*big.Int, error) {
	k := len(counts)
	if caps == nil {
		caps = make([]int, k)
		for i := range caps {
			caps[i] = 1
		}
	}
	if len(caps) != k {
		return nil, fmt.Errorf("ecs: len(caps)=%d != len(counts)=%d", len(caps), len(counts))
	}
	total := 0
	for i := 0; i < k; i++ {
		if counts[i] < 0 {
			return nil, errors.New("ecs: negative count")
		}
		if caps[i] < 1 {
			return nil, errors.New("ecs: cap must be >= 1")
		}
		total += counts[i]
	}
	if total == 0 {
		return one(), nil
	}
	prod := []*big.Int{one()}
	den := oneCopy()
	for i := 0; i < k; i++ {
		prod = conv(prod, Tpoly(counts[i], caps[i]))
		den.Mul(den, factorial(counts[i]))
	}
	num := new(big.Int)
	var tmp big.Int
	for J, c := range prod {
		if c.Sign() != 0 {
			tmp.Mul(c, factorial(J))
			num.Add(num, &tmp)
		}
	}
	q, rem := new(big.Int).QuoRem(num, den, new(big.Int))
	if rem.Sign() != 0 {
		return nil, errors.New("ecs: count was not an integer")
	}
	return q, nil
}

func oneCopy() *big.Int { return new(big.Int).SetInt64(1) }

// Feasible reports whether at least one valid arrangement exists.
func Feasible(counts, caps []int) bool {
	a, err := CountValid(counts, caps)
	return err == nil && a.Sign() > 0
}

// ---------------------------------------------------------------- sampler

// Options configures a Sampler.
type Options struct {
	// Caps[i] is the maximum run length of category i (default 1: no two adjacent).
	// nil means all caps are 1.
	Caps []int
	// Previous is the category of the item already at the end of the prefix
	// (for continuing an existing queue). nil means no prefix.
	Previous *int
	// PreviousRun is how many times Previous already occurred consecutively at the end
	// of the prefix. 0 is treated as 1 when Previous != nil.
	PreviousRun int
	// PreviousCap is the run cap of Previous when Previous is not one of the categories
	// (e.g. a track from an artist with no remaining tracks). Default 1.
	PreviousCap int
}

// Sampler draws valid words one category at a time, uniformly at random over all valid completions.
type Sampler struct {
	m    []int
	r    []int
	k    int
	prev int // -1 means none
	ell  int
	rem  int

	hall   []*big.Int
	hminus map[int][]*big.Int
}

// NewSampler validates the input and creates a sampler positioned at the start.
// It does not check feasibility; ExactShuffle/Unrank do. If Z is zero on the first
// Next/Weights call, an error is returned.
func NewSampler(counts []int, opt Options) (*Sampler, error) {
	k := len(counts)
	if opt.Caps != nil && len(opt.Caps) != k {
		return nil, fmt.Errorf("ecs: len(caps)=%d != len(counts)=%d", len(opt.Caps), k)
	}
	s := &Sampler{
		k:      k,
		prev:   -1,
		hminus: map[int][]*big.Int{},
	}
	for i := 0; i < k; i++ {
		if counts[i] < 0 {
			return nil, errors.New("ecs: negative count")
		}
		c := 1
		if opt.Caps != nil {
			c = opt.Caps[i]
		}
		if c < 1 {
			return nil, errors.New("ecs: cap must be >= 1")
		}
		s.m = append(s.m, counts[i])
		s.r = append(s.r, c)
		s.rem += counts[i]
	}
	if opt.Previous != nil {
		p := *opt.Previous
		if p < 0 {
			return nil, errors.New("ecs: negative previous category")
		}
		if p < k {
			s.prev = p
		} else {
			capv := opt.PreviousCap
			if capv < 1 {
				capv = 1
			}
			s.m = append(s.m, 0)
			s.r = append(s.r, capv)
			s.k++
			s.prev = p
		}
		if opt.PreviousRun > 0 {
			s.ell = opt.PreviousRun
		} else {
			s.ell = 1
		}
	}
	return s, nil
}

// Remaining returns a copy of the remaining counts.
func (s *Sampler) Remaining() []int {
	out := make([]int, len(s.m))
	copy(out, s.m)
	return out
}

func (s *Sampler) hallPoly() []*big.Int {
	if s.hall != nil {
		return s.hall
	}
	h := []*big.Int{one()}
	for i := 0; i < s.k; i++ {
		h = conv(h, Tpoly(s.m[i], s.r[i]))
	}
	s.hall = h
	return h
}

func (s *Sampler) hMinus(c int) ([]*big.Int, error) {
	if h, ok := s.hminus[c]; ok {
		return h, nil
	}
	h, err := polyDivExactMonic(s.hallPoly(), Tpoly(s.m[c], s.r[c]))
	if err != nil {
		return nil, err
	}
	s.hminus[c] = h
	return h, nil
}

// Weights returns the exact completion count for each possible next category (weights[c] is
// zero when c cannot be next) and Z = sum(weights). It does not modify the sampler state.
func (s *Sampler) Weights() ([]*big.Int, *big.Int, error) {
	k := s.k
	prodFact := oneCopy()
	for _, x := range s.m {
		prodFact.Mul(prodFact, factorial(x))
	}
	// Candidates with the same (count, cap) share the same T polynomial, hence the same
	// H = Q/T, the same V, W(s) and R chain; compute the chain once per signature.
	chains := make(map[[2]int][]*big.Int)
	var tmp big.Int
	for c := 0; c < k; c++ {
		mc := s.m[c]
		if mc == 0 {
			continue
		}
		sig := [2]int{mc, s.r[c]}
		if _, ok := chains[sig]; ok {
			continue
		}
		H, err := s.hMinus(c)
		if err != nil {
			return nil, nil, err
		}
		V := make([]*big.Int, mc+1)
		for b := range V {
			V[b] = new(big.Int)
		}
		for a, ha := range H {
			if ha.Sign() == 0 {
				continue
			}
			for b := 0; b <= mc; b++ {
				tmp.Mul(ha, factorial(a+b))
				V[b].Add(V[b], &tmp)
			}
		}
		D := new(big.Int).Quo(prodFact, factorial(mc))
		Ws := make([]*big.Int, mc+1)
		for sv := 0; sv <= mc; sv++ {
			T := Tpoly(sv, s.r[c])
			num := new(big.Int)
			for b, tb := range T {
				if tb.Sign() != 0 {
					tmp.Mul(tb, V[b])
					num.Add(num, &tmp)
				}
			}
			den := new(big.Int).Mul(factorial(sv), D)
			q, rem := new(big.Int).QuoRem(num, den, new(big.Int))
			if rem.Sign() != 0 {
				return nil, nil, errors.New("ecs: non-integer W")
			}
			Ws[sv] = q
		}
		R := make([]*big.Int, mc+1)
		R[0] = new(big.Int).Set(Ws[0])
		rc := s.r[c]
		for sv := 1; sv <= mc; sv++ {
			acc := new(big.Int).Set(Ws[sv])
			lo := sv - rc
			if lo < 0 {
				lo = 0
			}
			for j := lo; j < sv; j++ {
				acc.Sub(acc, R[j])
			}
			R[sv] = acc
		}
		chains[sig] = R
	}
	weights := make([]*big.Int, k)
	for c := 0; c < k; c++ {
		weights[c] = new(big.Int)
		mc := s.m[c]
		if mc == 0 {
			continue
		}
		R := chains[[2]int{mc, s.r[c]}]
		var runLeft int
		if s.prev >= 0 && c == s.prev {
			runLeft = s.r[c] - s.ell
		} else {
			runLeft = s.r[c]
		}
		if runLeft > 0 {
			lo := mc - runLeft
			if lo < 0 {
				lo = 0
			}
			for j := lo; j < mc; j++ {
				weights[c].Add(weights[c], R[j])
			}
		}
	}
	Z := new(big.Int)
	for _, w := range weights {
		Z.Add(Z, w)
	}
	return weights, Z, nil
}

// chooseAndAdvance picks the category whose weight block contains u (0 <= u < Z),
// returns the category and the offset inside its block (u minus preceding weights),
// and advances the sampler state.
func (s *Sampler) chooseAndAdvance(weights []*big.Int, Z, u *big.Int) (int, *big.Int, error) {
	if Z.Sign() <= 0 {
		if s.rem == 0 {
			return -1, nil, errors.New("ecs: sampler is exhausted")
		}
		return -1, nil, ErrInfeasible
	}
	if u.Sign() < 0 || u.Cmp(Z) >= 0 {
		return -1, nil, errors.New("ecs: rank out of range")
	}
	chosen := -1
	rest := new(big.Int).Set(u)
	for c, w := range weights {
		if rest.Cmp(w) < 0 {
			chosen = c
			break
		}
		rest.Sub(rest, w)
	}
	if chosen < 0 {
		return -1, nil, errors.New("ecs: internal error: no category chosen")
	}
	// incremental product update: hall_new = hminus[chosen] * T^(m[chosen]-1, r[chosen])
	hm, err := s.hMinus(chosen)
	if err != nil {
		return -1, nil, err
	}
	s.m[chosen]--
	newP := Tpoly(s.m[chosen], s.r[chosen])
	s.hall = conv(hm, newP)
	s.hminus = map[int][]*big.Int{}
	s.rem--
	if s.prev == chosen {
		s.ell++
	} else {
		s.prev = chosen
		s.ell = 1
	}
	return chosen, rest, nil
}

// Next draws the next category using rng (math/rand), uniformly over valid completions.
func (s *Sampler) Next(rng *rand.Rand) (int, error) {
	weights, Z, err := s.Weights()
	if err != nil {
		return -1, err
	}
	if Z.Sign() <= 0 {
		if s.rem == 0 {
			return -1, errors.New("ecs: sampler is exhausted")
		}
		return -1, ErrInfeasible
	}
	u := new(big.Int).Rand(rng, Z)
	c, _, err := s.chooseAndAdvance(weights, Z, u)
	return c, err
}

// NextCrypto is like Next but uses crypto/rand.
func (s *Sampler) NextCrypto() (int, error) {
	weights, Z, err := s.Weights()
	if err != nil {
		return -1, err
	}
	if Z.Sign() <= 0 {
		if s.rem == 0 {
			return -1, errors.New("ecs: sampler is exhausted")
		}
		return -1, ErrInfeasible
	}
	u, err := crand.Int(crand.Reader, Z)
	if err != nil {
		return -1, err
	}
	c, _, err := s.chooseAndAdvance(weights, Z, u)
	return c, err
}

// Shuffle draws the whole remaining word with rng.
func (s *Sampler) Shuffle(rng *rand.Rand) ([]int, error) {
	out := make([]int, 0, s.rem)
	for s.rem > 0 {
		c, err := s.Next(rng)
		if err != nil {
			return nil, err
		}
		out = append(out, c)
	}
	return out, nil
}

// ShuffleCrypto draws the whole remaining word using crypto/rand.
func (s *Sampler) ShuffleCrypto() ([]int, error) {
	out := make([]int, 0, s.rem)
	for s.rem > 0 {
		c, err := s.NextCrypto()
		if err != nil {
			return nil, err
		}
		out = append(out, c)
	}
	return out, nil
}

// ExactShuffle returns a uniformly random valid word with the given content and options.
func ExactShuffle(counts []int, opt Options, rng *rand.Rand) ([]int, error) {
	s, err := NewSampler(counts, opt)
	if err != nil {
		return nil, err
	}
	if s.rem == 0 {
		return []int{}, nil
	}
	out, err := s.Shuffle(rng)
	if errors.Is(err, ErrInfeasible) {
		return nil, ErrInfeasible
	}
	return out, err
}

// Unrank returns the valid word with the given rank in lexicographic order, 0 <= rank < A(n).
// It is the deterministic counterpart of ExactShuffle: drawing a uniform rank and unranking it
// gives the same distribution, reproducibly.
func Unrank(counts []int, opt Options, rank *big.Int) ([]int, error) {
	s, err := NewSampler(counts, opt)
	if err != nil {
		return nil, err
	}
	out := make([]int, 0, s.rem)
	if s.rem == 0 {
		if rank.Sign() != 0 {
			return nil, errors.New("ecs: rank out of range")
		}
		return out, nil
	}
	r := new(big.Int).Set(rank)
	first := true
	for s.rem > 0 {
		weights, Z, err := s.Weights()
		if err != nil {
			return nil, err
		}
		if first {
			first = false
			if Z.Sign() <= 0 {
				return nil, ErrInfeasible
			}
			if r.Sign() < 0 || r.Cmp(Z) >= 0 {
				return nil, errors.New("ecs: rank out of range")
			}
		}
		c, rest, err := s.chooseAndAdvance(weights, Z, r)
		if err != nil {
			return nil, err
		}
		out = append(out, c)
		r = rest
	}
	return out, nil
}

// AssignTracks fills the sampled category word with concrete items.
// tracks[i] holds the distinct items of category i; within each category the items are
// permuted uniformly at random, which turns a uniform category word into a uniform
// valid track permutation.
func AssignTracks[T any](word []int, tracks [][]T, rng *rand.Rand) ([]T, error) {
	pools := make([][]T, len(tracks))
	for i, tr := range tracks {
		pools[i] = append([]T(nil), tr...)
		rng.Shuffle(len(pools[i]), func(a, b int) { pools[i][a], pools[i][b] = pools[i][b], pools[i][a] })
	}
	used := make([]int, len(tracks))
	out := make([]T, 0, len(word))
	for _, c := range word {
		if c < 0 || c >= len(pools) {
			return nil, fmt.Errorf("ecs: category %d out of range", c)
		}
		if used[c] >= len(pools[c]) {
			return nil, fmt.Errorf("ecs: category %d used more often than it has tracks", c)
		}
		out = append(out, pools[c][used[c]])
		used[c]++
	}
	return out, nil
}
