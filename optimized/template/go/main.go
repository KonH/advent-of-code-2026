// Command day__DD__ solves Advent of Code 2026 day __D__ (optimized set).
//
//	day__DD__ <input>               print both answers
//	day__DD__ <input> --bench N     also print median in-process timings over N iterations
//
// Same harness and timing protocol as the baseline; the input is passed to Parse as bytes.
package main

import (
	"fmt"
	"os"
	"slices"
	"strconv"
	"time"
)

func main() {
	if len(os.Args) < 2 {
		fmt.Fprintln(os.Stderr, "usage: day__DD__ <input> [--bench N]")
		os.Exit(2)
	}
	data, err := os.ReadFile(os.Args[1])
	if err != nil {
		fmt.Fprintln(os.Stderr, err)
		os.Exit(1)
	}
	in := Parse(data)
	fmt.Println("part1:", Part1(in))
	fmt.Println("part2:", Part2(in))
	if len(os.Args) == 4 && os.Args[2] == "--bench" {
		n, _ := strconv.Atoi(os.Args[3])
		bench(data, n)
	}
}

func bench(data []byte, n int) {
	parse := make([]time.Duration, n)
	p1 := make([]time.Duration, n)
	p2 := make([]time.Duration, n)
	var sink int64
	for i := range n {
		t0 := time.Now()
		in := Parse(data)
		t1 := time.Now()
		sink ^= fold(Part1(in))
		t2 := time.Now()
		sink ^= fold(Part2(in))
		t3 := time.Now()
		parse[i], p1[i], p2[i] = t1.Sub(t0), t2.Sub(t1), t3.Sub(t2)
	}
	fmt.Printf("bench iters=%d parse_ns=%d part1_ns=%d part2_ns=%d sink=%d\n",
		n, median(parse), median(p1), median(p2), sink&1)
}

func median(d []time.Duration) int64 {
	slices.Sort(d)
	return d[len(d)/2].Nanoseconds()
}
