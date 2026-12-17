// Command ecs is a small CLI around the Exact Constrained Shuffle library.
package main

import (
	"flag"
	"fmt"
	"math/big"
	mrand "math/rand"
	"os"
	"strings"

	ecs "exactshuffle"
)

func parseCounts(s string) ([]int, error) {
	parts := strings.Split(strings.TrimSpace(s), ",")
	out := make([]int, len(parts))
	for i, p := range parts {
		p = strings.TrimSpace(p)
		var v int
		if _, err := fmt.Sscanf(p, "%d", &v); err != nil || v < 0 {
			return nil, fmt.Errorf("bad count %q", p)
		}
		out[i] = v
	}
	return out, nil
}

func parseCaps(s string) ([]int, error) {
	if strings.TrimSpace(s) == "" {
		return nil, nil
	}
	return parseCounts(s)
}

func printWord(w []int) {
	for i, x := range w {
		if i > 0 {
			fmt.Print(" ")
		}
		fmt.Print(x)
	}
	fmt.Println()
}

func main() {
	if len(os.Args) < 2 {
		fmt.Fprintln(os.Stderr, "usage: ecs <count|shuffle|weights|unrank> --counts c1,c2,... [flags]")
		os.Exit(2)
	}
	cmd := os.Args[1]
	fs := flag.NewFlagSet(cmd, flag.ExitOnError)
	countsStr := fs.String("counts", "", "category multiplicities, e.g. 6,6,6,6,6")
	capsStr := fs.String("caps", "", "optional per-category max run lengths, e.g. 1,1,1,1,1 (default all 1)")
	prev := fs.Int("prev", -1, "category of the item already at the end of the prefix")
	run := fs.Int("run", 0, "how many times prev already occurred consecutively")
	prevCap := fs.Int("prev-cap", 1, "run cap of prev when prev is not one of the categories")
	seed := fs.Int64("seed", -1, "PRNG seed for shuffle; -1 means crypto/rand")
	rankStr := fs.String("rank", "", "rank for unrank")
	_ = fs.Parse(os.Args[2:])

	counts, err := parseCounts(*countsStr)
	if err != nil || len(counts) == 0 {
		fmt.Fprintf(os.Stderr, "ecs: invalid --counts: %v\n", err)
		os.Exit(2)
	}
	caps, err := parseCaps(*capsStr)
	if err != nil {
		fmt.Fprintf(os.Stderr, "ecs: invalid --caps: %v\n", err)
		os.Exit(2)
	}
	opt := ecs.Options{Caps: caps, PreviousRun: *run, PreviousCap: *prevCap}
	if *prev >= 0 {
		p := *prev
		opt.Previous = &p
	}
	switch cmd {
	case "count":
		a, err := ecs.CountValid(counts, caps)
		if err != nil {
			fmt.Fprintln(os.Stderr, "ecs:", err)
			os.Exit(1)
		}
		fmt.Println(a.String())
	case "weights":
		s, err := ecs.NewSampler(counts, opt)
		if err != nil {
			fmt.Fprintln(os.Stderr, "ecs:", err)
			os.Exit(1)
		}
		w, z, err := s.Weights()
		if err != nil {
			fmt.Fprintln(os.Stderr, "ecs:", err)
			os.Exit(1)
		}
		for i, x := range w {
			if i > 0 {
				fmt.Print(" ")
			}
			fmt.Print(x.String())
		}
		fmt.Println()
		_ = z
	case "shuffle":
		var w []int
		if *seed < 0 {
			s, err := ecs.NewSampler(counts, opt)
			if err != nil {
				fmt.Fprintln(os.Stderr, "ecs:", err)
				os.Exit(1)
			}
			w, err = s.ShuffleCrypto()
			if err != nil {
				fmt.Fprintln(os.Stderr, "ecs:", err)
				os.Exit(1)
			}
		} else {
			rng := mrand.New(mrand.NewSource(*seed))
			w, err = ecs.ExactShuffle(counts, opt, rng)
			if err != nil {
				fmt.Fprintln(os.Stderr, "ecs:", err)
				os.Exit(1)
			}
		}
		printWord(w)
	case "unrank":
		rank, ok := new(big.Int).SetString(strings.TrimSpace(*rankStr), 10)
		if !ok {
			fmt.Fprintln(os.Stderr, "ecs: invalid --rank")
			os.Exit(2)
		}
		w, err := ecs.Unrank(counts, opt, rank)
		if err != nil {
			fmt.Fprintln(os.Stderr, "ecs:", err)
			os.Exit(1)
		}
		printWord(w)
	default:
		fmt.Fprintf(os.Stderr, "ecs: unknown command %q\n", cmd)
		os.Exit(2)
	}
}
