package main

import (
	"math/rand"
	"strings"
	"testing"
)

const example = "Seed: abcde\nPassword start: 60\nPassword length: 8\n"

func TestParse(t *testing.T) {
	if got, want := Parse([]byte(example)), (Input{"abcde", 60, 8}); got != want {
		t.Fatalf("Parse = %+v, want %+v", got, want)
	}
}

func TestExtendExample(t *testing.T) {
	if got := Extend("abcde", 4); got != "abcdeacbedccaed" {
		t.Fatalf("Extend(4) = %s", got)
	}
}

func TestPart1Example(t *testing.T) {
	if got := Part1(Parse([]byte(example))); got != "dceacbed" {
		t.Fatalf("Part1 = %s, want dceacbed", got)
	}
}

func TestPart2Example(t *testing.T) {
	if got := Part2(Parse([]byte(example))); got != "edebcaac" {
		t.Fatalf("Part2 = %s, want edebcaac", got)
	}
}

// TestRangesBruteForce compares the range lookup with the explicitly built string.
func TestRangesBruteForce(t *testing.T) {
	for _, seed := range []string{"abcde", "xyzzyq", "abcdefghijklmn"} {
		built := Extend(seed, 300)
		if got := Password(seed, 1, int64(len(built))); got != built {
			t.Fatalf("seed %s: lookup differs from brute force", seed)
		}
	}
	rng := rand.New(rand.NewSource(8))
	letters := func(n int) string {
		var b strings.Builder
		for range n {
			b.WriteByte(byte('a' + rng.Intn(26)))
		}
		return b.String()
	}
	for range 300 {
		seed := letters(2 + rng.Intn(15))
		full := Extend(seed, 120)
		n := rng.Intn(200)
		s := 1 + rng.Intn(len(full)-n)
		if got := Password(seed, int64(s), int64(n)); got != full[s-1:s-1+n] {
			t.Fatalf("seed %s start %d len %d: %s != %s", seed, s, n, got, full[s-1:s-1+n])
		}
	}
	long := letters(300)
	full := Extend(long, 60)
	for s := 1; s+40 <= len(full); s += 37 {
		if got := Password(long, int64(s), 40); got != full[s-1:s+39] {
			t.Fatalf("long seed start %d", s)
		}
	}
}
