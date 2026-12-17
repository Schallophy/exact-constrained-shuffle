package ecs

import (
	"fmt"
	"math"
	"math/big"
	"math/rand"
	"sort"
	"strings"
	"testing"
)

// ---------------------------------------------------------------- brute force helpers

func bruteWords(counts, caps []int) [][]int {
	k := len(counts)
	rem := append([]int(nil), counts...)
	var cur []int
	var res [][]int
	var rec func(prev, run int)
	rec = func(prev, run int) {
		left := 0
		for _, x := range rem {
			left += x
		}
		if left == 0 {
			res = append(res, append([]int(nil), cur...))
			return
		}
		for c := 0; c < k; c++ {
			if rem[c] == 0 {
				continue
			}
			if c == prev && run >= caps[c] {
				continue
			}
			rem[c]--
			cur = append(cur, c)
			if c == prev {
				rec(c, run+1)
			} else {
				rec(c, 1)
			}
			cur = cur[:len(cur)-1]
			rem[c]++
		}
	}
	rec(-1, 0)
	return res
}

func wordKey(w []int) string {
	var b strings.Builder
	for _, x := range w {
		b.WriteByte(byte('a' + x))
	}
	return b.String()
}

func seqValid(seq []int, caps []int) bool {
	run, last := 0, -1
	for _, x := range seq {
		if x == last {
			run++
		} else {
			last, run = x, 1
		}
		if run > caps[x] {
			return false
		}
	}
	return true
}

func genContents(k, N int) [][]int {
	if k == 1 {
		return [][]int{{N}}
	}
	var out [][]int
	for first := 0; first <= N; first++ {
		for _, rest := range genContents(k-1, N-first) {
			out = append(out, append([]int{first}, rest...))
		}
	}
	return out
}

func capsProduct(k int) [][]int {
	out := [][]int{{}}
	for i := 0; i < k; i++ {
		var next [][]int
		for _, c := range out {
			next = append(next, append(append([]int(nil), c...), 1))
			next = append(next, append(append([]int(nil), c...), 2))
		}
		out = next
	}
	return out
}

func intsEqual(a, b []int) bool {
	if len(a) != len(b) {
		return false
	}
	for i := range a {
		if a[i] != b[i] {
			return false
		}
	}
	return true
}

// ---------------------------------------------------------------- tests

func TestCountMatchesBruteForce(t *testing.T) {
	checked := 0
	for k := 2; k <= 4; k++ {
		for N := 0; N <= 7; N++ {
			if k == 4 && N > 6 {
				continue
			}
			for _, counts := range genContents(k, N) {
				for _, caps := range capsProduct(k) {
					bf := bruteWords(counts, caps)
					cv, err := CountValid(counts, caps)
					if err != nil {
						t.Fatalf("CountValid(%v,%v): %v", counts, caps, err)
					}
					if cv.Int64() != int64(len(bf)) {
						t.Fatalf("count mismatch counts=%v caps=%v got %s want %d", counts, caps, cv, len(bf))
					}
					// feasibility criterion: n_i <= r_i * (N - n_i + 1)
					crit := true
					for i := 0; i < k; i++ {
						if counts[i] > caps[i]*(N-counts[i]+1) {
							crit = false
						}
					}
					if (cv.Sign() > 0) != crit {
						t.Fatalf("feasibility mismatch counts=%v caps=%v A=%s crit=%v", counts, caps, cv, crit)
					}
					checked++
				}
			}
		}
	}
	t.Logf("count test: %d (counts,caps) cases match brute force; feasibility criterion holds", checked)
}

func TestWeightsMatchBruteForce(t *testing.T) {
	type state struct {
		m    []int
		prev int
		ell  int
	}
	key := func(m []int, prev, ell int) string {
		return fmt.Sprintf("%v|%d|%d", m, prev, ell)
	}
	cases := []struct {
		counts, caps []int
	}{
		{[]int{2, 1, 1}, []int{1, 1, 1}},
		{[]int{2, 2, 1}, []int{1, 1, 1}},
		{[]int{3, 1, 1}, []int{1, 1, 1}},
		{[]int{2, 2, 2}, []int{1, 1, 1}},
		{[]int{3, 2, 1}, []int{1, 1, 1}},
		{[]int{2, 2, 1, 1}, []int{1, 1, 1, 1}},
		{[]int{2, 2, 2}, []int{2, 2, 2}},
		{[]int{3, 1, 2}, []int{2, 1, 2}},
		{[]int{1, 1, 1}, []int{2, 2, 2}},
		{[]int{4, 2, 2}, []int{2, 2, 2}},
	}
	statesChecked, pairsChecked := 0, 0
	for _, cs := range cases {
		counts, caps := cs.counts, cs.caps
		k := len(counts)
		words := bruteWords(counts, caps)
		states := map[string]state{}
		add := func(m []int, prev, ell int) {
			states[key(m, prev, ell)] = state{append([]int(nil), m...), prev, ell}
		}
		add(counts, -1, 0)
		for _, w := range words {
			rem := append([]int(nil), counts...)
			run, prev := 0, -1
			for _, c := range w {
				rem[c]--
				if c == prev {
					run++
				} else {
					prev, run = c, 1
				}
				add(rem, prev, run)
			}
		}
		for p := 0; p < k; p++ {
			add(counts, p, 1)
		}
		for _, st := range states {
			opt := Options{Caps: caps}
			if st.prev >= 0 {
				p := st.prev
				opt.Previous = &p
				opt.PreviousRun = st.ell
			}
			s, err := NewSampler(st.m, opt)
			if err != nil {
				t.Fatal(err)
			}
			weights, Z, err := s.Weights()
			if err != nil {
				t.Fatal(err)
			}
			// brute force completion counts from this state
			var prefix []int
			if st.prev >= 0 {
				for i := 0; i < st.ell; i++ {
					prefix = append(prefix, st.prev)
				}
			}
			bf := bruteWords(st.m, caps)
			sum := big.NewInt(0)
			for c := 0; c < k; c++ {
				cnt := int64(0)
				for _, w := range bf {
					if len(w) > 0 && w[0] == c && seqValid(append(append([]int(nil), prefix...), w...), caps) {
						cnt++
					}
				}
				if weights[c].Int64() != cnt {
					t.Fatalf("weight mismatch m=%v caps=%v prev=%d ell=%d c=%d got %s want %d",
						st.m, caps, st.prev, st.ell, c, weights[c], cnt)
				}
				sum.Add(sum, weights[c])
				pairsChecked++
			}
			if Z.Cmp(sum) != 0 {
				t.Fatalf("Z mismatch m=%v prev=%d ell=%d: %s vs %s", st.m, st.prev, st.ell, Z, sum)
			}
			statesChecked++
		}
	}
	t.Logf("weight test: %d states, %d (state,candidate) pairs match brute force completions", statesChecked, pairsChecked)
}

func chi2Check(t *testing.T, label string, freq map[string]int, allowed []string, trials int) {
	t.Helper()
	exp := float64(trials) / float64(len(allowed))
	chi2 := 0.0
	allowedSet := map[string]bool{}
	for _, w := range allowed {
		allowedSet[w] = true
		f := float64(freq[w])
		chi2 += (f - exp) * (f - exp) / exp
	}
	for w := range freq {
		if !allowedSet[w] {
			t.Fatalf("%s: sampled word %q is not allowed", label, w)
		}
	}
	df := float64(len(allowed) - 1)
	thr := df + 4.5*math.Sqrt(2*df) + 20
	t.Logf("%s: allowed=%d trials=%d chi2=%.1f df=%v (threshold~%.0f)", label, len(allowed), trials, chi2, df, thr)
	if chi2 >= thr {
		t.Fatalf("%s: chi2=%.1f exceeds threshold %.1f", label, chi2, thr)
	}
}

func TestUniformity(t *testing.T) {
	rng := rand.New(rand.NewSource(12345))
	type tc struct {
		counts, caps []int
		trials       int
	}
	cases := []tc{
		{[]int{2, 2, 1}, []int{1, 1, 1}, 20000},
		{[]int{3, 1, 1}, []int{1, 1, 1}, 12000},
		{[]int{2, 2, 2}, []int{1, 1, 1}, 30000},
		{[]int{2, 2, 1, 1}, []int{1, 1, 1, 1}, 40000},
		{[]int{3, 2, 1}, []int{2, 2, 1}, 25000},
		{[]int{3, 3}, []int{2, 2}, 20000},
		{[]int{7, 3, 3}, []int{1, 1, 1}, 20000},
		{[]int{1, 2, 3}, []int{1, 1, 1}, 20000},
	}
	for _, c := range cases {
		bf := bruteWords(c.counts, c.caps)
		allowed := make([]string, len(bf))
		for i, w := range bf {
			allowed[i] = wordKey(w)
		}
		freq := map[string]int{}
		for i := 0; i < c.trials; i++ {
			w, err := ExactShuffle(c.counts, Options{Caps: c.caps}, rng)
			if err != nil {
				t.Fatal(err)
			}
			freq[wordKey(w)]++
		}
		chi2Check(t, fmt.Sprintf("uniformity counts=%v caps=%v", c.counts, c.caps), freq, allowed, c.trials)
	}
}

func TestContinuation(t *testing.T) {
	rng := rand.New(rand.NewSource(7))
	trials := 20000
	// r=1, external previous
	{
		counts, caps := []int{2, 2, 1}, []int{1, 1, 1}
		p := 0
		bf := bruteWords(counts, caps)
		var allowed []string
		for _, w := range bf {
			if w[0] != 0 {
				allowed = append(allowed, wordKey(w))
			}
		}
		freq := map[string]int{}
		for i := 0; i < trials; i++ {
			w, err := ExactShuffle(counts, Options{Caps: caps, Previous: &p}, rng)
			if err != nil {
				t.Fatal(err)
			}
			if w[0] == 0 {
				t.Fatal("first category equals previous with cap 1")
			}
			freq[wordKey(w)]++
		}
		chi2Check(t, "continuation r=1 prev=0", freq, allowed, trials)
	}
	// run cap 2, trailing run 1 and 2
	for _, ell := range []int{1, 2} {
		counts, caps := []int{3, 2, 1}, []int{2, 2, 1}
		p := 0
		bf := bruteWords(counts, caps)
		var allowed []string
		for _, w := range bf {
			prefix := []int{}
			for i := 0; i < ell; i++ {
				prefix = append(prefix, 0)
			}
			if seqValid(append(prefix, w...), caps) {
				allowed = append(allowed, wordKey(w))
			}
		}
		freq := map[string]int{}
		for i := 0; i < trials; i++ {
			w, err := ExactShuffle(counts, Options{Caps: caps, Previous: &p, PreviousRun: ell}, rng)
			if err != nil {
				t.Fatal(err)
			}
			seq := append(make([]int, ell), w...)
			if !seqValid(seq, caps) {
				t.Fatalf("continuation sample invalid: %v", seq)
			}
			freq[wordKey(w)]++
		}
		chi2Check(t, fmt.Sprintf("continuation cap=2 ell=%d", ell), freq, allowed, trials)
	}
}

func TestBoundaryAndDistinct(t *testing.T) {
	rng := rand.New(rand.NewSource(5))
	// (25,12,12): max count == (N+1)/2, forced alternation, count = C(24,12)
	a, err := CountValid([]int{25, 12, 12}, nil)
	if err != nil {
		t.Fatal(err)
	}
	if a.Int64() != 2704156 {
		t.Fatalf("CountValid(25,12,12) = %s, want 2704156", a)
	}
	for i := 0; i < 100; i++ {
		w, err := ExactShuffle([]int{25, 12, 12}, Options{}, rng)
		if err != nil {
			t.Fatal(err)
		}
		for j := 0; j < 25; j++ {
			if w[2*j] != 0 {
				t.Fatalf("boundary sample is not alternating: %v", w)
			}
		}
		for j := 0; j < 24; j++ {
			if w[2*j+1] == 0 {
				t.Fatalf("boundary sample is not alternating: %v", w)
			}
		}
	}
	// distinct counts (1,2,3,4) validity
	counts := []int{1, 2, 3, 4}
	w, err := ExactShuffle(counts, Options{}, rng)
	if err != nil {
		t.Fatal(err)
	}
	if !seqValid(w, []int{1, 1, 1, 1}) {
		t.Fatalf("invalid word %v", w)
	}
	seen := map[int]int{}
	for _, c := range w {
		seen[c]++
	}
	for c, n := range counts {
		if seen[c] != n {
			t.Fatalf("content mismatch: %v vs %v", seen, counts)
		}
	}
	// infeasible
	if _, err := ExactShuffle([]int{3, 1}, Options{}, rng); err != ErrInfeasible {
		t.Fatalf("infeasible (3,1): got err=%v, want ErrInfeasible", err)
	}
	// cap=2 feasibility boundary
	if c, _ := CountValid([]int{5, 1}, []int{2, 2}); c.Sign() != 0 {
		t.Fatalf("(5,1) cap2 should be infeasible, got %s", c)
	}
	if c, _ := CountValid([]int{4, 1}, []int{2, 2}); c.Int64() != 1 {
		t.Fatalf("(4,1) cap2 should have 1 valid word, got %s", c)
	}
}

func TestUnrankEnumeratesExactly(t *testing.T) {
	type tc struct {
		counts, caps []int
	}
	cases := []tc{
		{[]int{2, 2, 1}, []int{1, 1, 1}},
		{[]int{2, 2, 1, 1}, []int{1, 1, 1, 1}},
		{[]int{3, 2, 1}, []int{2, 2, 1}},
		{[]int{1, 2, 3}, []int{1, 1, 1}},
	}
	for _, c := range cases {
		bf := bruteWords(c.counts, c.caps)
		bfKeys := make([]string, len(bf))
		for i, w := range bf {
			bfKeys[i] = wordKey(w)
		}
		sort.Strings(bfKeys)
		A, _ := CountValid(c.counts, c.caps)
		if A.Int64() != int64(len(bfKeys)) {
			t.Fatalf("count mismatch for %v", c.counts)
		}
		got := make([]string, 0, len(bfKeys))
		for r := int64(0); r < A.Int64(); r++ {
			w, err := Unrank(c.counts, Options{Caps: c.caps}, big.NewInt(r))
			if err != nil {
				t.Fatalf("Unrank(%v, %d): %v", c.counts, r, err)
			}
			got = append(got, wordKey(w))
		}
		if !intsEqualStr(got, bfKeys) {
			t.Fatalf("Unrank order for %v:\n got %v\nwant %v", c.counts, got, bfKeys)
		}
		if _, err := Unrank(c.counts, Options{Caps: c.caps}, A); err == nil {
			t.Fatalf("Unrank with rank == A should fail")
		}
	}
}

func intsEqualStr(a, b []string) bool {
	if len(a) != len(b) {
		return false
	}
	for i := range a {
		if a[i] != b[i] {
			return false
		}
	}
	return true
}

func TestUnrankWithContinuation(t *testing.T) {
	p := 0
	counts, caps := []int{3, 2, 1}, []int{2, 2, 1}
	opt := Options{Caps: caps, Previous: &p, PreviousRun: 2}
	A, _ := CountValid(counts, caps)
	// total valid completions given prefix equals first Z from Weights
	s, _ := NewSampler(counts, opt)
	_, Z, err := s.Weights()
	if err != nil {
		t.Fatal(err)
	}
	if A.Cmp(Z) < 0 {
		t.Fatal("Z cannot exceed A")
	}
	got := map[string]bool{}
	for r := int64(0); r < Z.Int64() && r < 200; r++ {
		w, err := Unrank(counts, opt, big.NewInt(r))
		if err != nil {
			t.Fatal(err)
		}
		seq := append([]int{0, 0}, w...)
		if !seqValid(seq, caps) {
			t.Fatalf("unranked word violates continuation: %v", seq)
		}
		k := wordKey(w)
		if got[k] {
			t.Fatalf("duplicate word from unrank: %v", w)
		}
		got[k] = true
	}
}

func TestAssignTracks(t *testing.T) {
	rng := rand.New(rand.NewSource(99))
	tracks := [][]string{{"a1", "a2"}, {"b1", "b2"}, {"c1"}}
	cat := map[string]int{"a1": 0, "a2": 0, "b1": 1, "b2": 1, "c1": 2}
	for i := 0; i < 200; i++ {
		w, err := ExactShuffle([]int{2, 2, 1}, Options{}, rng)
		if err != nil {
			t.Fatal(err)
		}
		out, err := AssignTracks(w, tracks, rng)
		if err != nil {
			t.Fatal(err)
		}
		if len(out) != 5 {
			t.Fatalf("len %d", len(out))
		}
		seen := map[string]bool{}
		for j, item := range out {
			if seen[item] {
				t.Fatalf("duplicate track %s", item)
			}
			seen[item] = true
			if j > 0 && cat[out[j-1]] == cat[item] {
				t.Fatalf("adjacent same artist in %v", out)
			}
		}
	}
}

func TestLargeInstancesValid(t *testing.T) {
	rng := rand.New(rand.NewSource(2024))
	cases := []struct {
		counts, caps []int
	}{
		{[]int{10, 10, 10, 10, 10, 10, 10, 10, 10, 10}, []int{1, 1, 1, 1, 1, 1, 1, 1, 1, 1}},
		{[]int{10, 10, 10, 10, 10, 10, 10, 10, 10, 10}, []int{2, 2, 2, 2, 2, 2, 2, 2, 2, 2}},
		{[]int{1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15}, []int{1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1}},
		{[]int{4, 3, 2, 5, 1, 6, 2}, []int{2, 1, 2, 1, 2, 1, 2}},
	}
	for _, c := range cases {
		a, err := CountValid(c.counts, c.caps)
		if err != nil || a.Sign() <= 0 {
			t.Fatalf("CountValid failed: %v", err)
		}
		for rep := 0; rep < 5; rep++ {
			w, err := ExactShuffle(c.counts, Options{Caps: c.caps}, rng)
			if err != nil {
				t.Fatalf("ExactShuffle: %v", err)
			}
			if !seqValid(w, c.caps) {
				t.Fatalf("invalid word for %v", c.counts)
			}
			cnt := map[int]int{}
			for _, x := range w {
				cnt[x]++
			}
			for i, n := range c.counts {
				if cnt[i] != n {
					t.Fatalf("content mismatch for %v", c.counts)
				}
			}
		}
	}
}
