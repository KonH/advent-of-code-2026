package main

import (
	"math/rand/v2"
	"testing"
)

const example = "rgbrgbrgbr\n?rv\no??v???y\n??bg?v??\n??b?????\n???\n"

const example2 = "rro??\n?g\n?g???\n??r?????\n??g?\n??\nyy?v?o\n???v\nb?g??\n?y??v?or\n????r?o\n??\n?????\n?r??v?r\n"

func TestMinPeriodExamples(t *testing.T) {
	in := Parse(example)
	for i, want := range []int{3, 2, 5, 4, 1, 1} {
		if got := MinPeriod(in[i]); got != want {
			t.Errorf("MinPeriod(%q) = %d, want %d", in[i], got, want)
		}
	}
}

func TestPart1Example(t *testing.T) {
	if got := Part1(Parse(example)); got != 16 {
		t.Fatalf("Part1 = %d, want 16", got)
	}
}

func TestPart2Example(t *testing.T) {
	if got := Part2(Parse(example2)); got != 16 {
		t.Fatalf("Part2 = %d, want 16", got)
	}
}

// bruteForce tries every program length p and checks it by printing: position i must match program[i%p],
// where each program slot takes the first known color of its class.
func bruteForce(code string) int {
	for p := 1; ; p++ {
		prog := make([]byte, p)
		ok := true
		for i := range len(code) {
			c := code[i]
			if c == '?' {
				continue
			}
			if prog[i%p] == 0 {
				prog[i%p] = c
			} else if prog[i%p] != c {
				ok = false
				break
			}
		}
		if ok {
			return p
		}
	}
}

func TestMinPeriodRandom(t *testing.T) {
	rng := rand.New(rand.NewPCG(4, 4))
	for range 2000 {
		p, n := 1+rng.IntN(12), 1+rng.IntN(60)
		prog := make([]byte, p)
		for i := range prog {
			prog[i] = "roygbv"[rng.IntN(6)]
		}
		b := make([]byte, n)
		for i := range b {
			if rng.IntN(3) == 0 {
				b[i] = '?'
			} else {
				b[i] = prog[i%p]
			}
			if rng.IntN(40) == 0 { // occasional noise breaks the planted period
				b[i] = "roygbv?"[rng.IntN(7)]
			}
		}
		if got, want := MinPeriod(string(b)), bruteForce(string(b)); got != want {
			t.Fatalf("MinPeriod(%q) = %d, brute force = %d", b, got, want)
		}
	}
}
