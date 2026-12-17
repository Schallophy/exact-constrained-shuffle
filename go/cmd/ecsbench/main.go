// Command ecsbench prints cold/warm single-shuffle timings for a few representative instances.
package main

import (
	"fmt"
	"math/rand"
	"sort"
	"time"

	ecs "exactshuffle"
)

func rep(n int) []int {
	c := make([]int, n)
	for i := range c {
		c[i] = 1
	}
	return c
}

func main() {
	type cfg struct {
		name   string
		counts []int
		caps   []int
	}
	seq := func(a, b int) []int {
		var c []int
		for i := a; i <= b; i++ {
			c = append(c, i)
		}
		return c
	}
	cfgs := []cfg{
		{"6x5", []int{6, 6, 6, 6, 6}, rep(5)},
		{"6x10", []int{6, 6, 6, 6, 6, 6, 6, 6, 6, 6}, rep(10)},
		{"10x10 cap1", []int{10, 10, 10, 10, 10, 10, 10, 10, 10, 10}, rep(10)},
		{"(25,12,12)", []int{25, 12, 12}, rep(3)},
		{"10x10 cap2", []int{10, 10, 10, 10, 10, 10, 10, 10, 10, 10}, rep(10)},
		{"1..8", seq(1, 8), rep(8)},
		{"1..10", seq(1, 10), rep(10)},
		{"1..12", seq(1, 12), rep(12)},
		{"1..15", seq(1, 15), rep(15)},
		{"1..20", seq(1, 20), rep(20)},
		{"1..25", seq(1, 25), rep(25)},
	}
	if len(cfgs) > 0 && cfgs[4].name == "10x10 cap2" {
		for i := range cfgs[4].caps {
			cfgs[4].caps[i] = 2
		}
	}
	fmt.Printf("%-14s %5s %4s %10s %10s\n", "instance", "N", "caps", "cold ms", "warm ms")
	for _, c := range cfgs {
		rng := rand.New(rand.NewSource(42))
		// cold: median of 3 with caches cleared before each run
		var colds []float64
		var w []int
		for r := 0; r < 3; r++ {
			ecs.ResetCaches()
			t := time.Now()
			var err error
			w, err = ecs.ExactShuffle(c.counts, ecs.Options{Caps: c.caps}, rng)
			if err != nil {
				panic(err)
			}
			colds = append(colds, float64(time.Since(t).Microseconds())/1000)
		}
		sort.Float64s(colds)
		// warm: 3 more runs, median
		var warms []float64
		for r := 0; r < 3; r++ {
			t := time.Now()
			var err error
			w, err = ecs.ExactShuffle(c.counts, ecs.Options{Caps: c.caps}, rng)
			if err != nil {
				panic(err)
			}
			warms = append(warms, float64(time.Since(t).Microseconds())/1000)
		}
		sort.Float64s(warms)
		_ = w
		capLabel := "1"
		for _, x := range c.caps {
			if x != 1 {
				capLabel = fmt.Sprint(x)
			}
		}
		N := 0
		for _, x := range c.counts {
			N += x
		}
		fmt.Printf("%-14s %5d %4s %10.1f %10.1f\n", c.name, N, capLabel, colds[1], warms[1])
	}
}
