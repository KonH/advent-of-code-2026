package main

import (
	"fmt"
	"math/rand"
	"strconv"
	"strings"
	"testing"
)

const example = `acc = acc + 48 if acc < 460
acc = 1538 - acc
acc = 2109 - acc if acc > 1055
acc = acc + 513
acc = acc + -8 if acc > 1554
acc = 3937 - acc
acc = 4773 - acc if acc > 2385
acc = acc + 1 if acc > 2380
acc = 4765 - acc if acc < 2382
acc = acc + -1 if acc < 2384
acc = 4769 - acc if acc < 2385
acc = acc + -359
`

func TestStatementSnippets(t *testing.T) {
	cases := []struct {
		prog string
		acc  int64
		want int64
	}{
		{"acc = acc + -3", 11, 8},
		{"acc = 93 - acc", 8, 85},
		{"acc = acc + 10 if acc < 100", 90, 100},
		{"acc = acc + 10 if acc < 100", 100, 100},
	}
	for _, c := range cases {
		if got := Run(Parse([]byte(c.prog)), c.acc); got != c.want {
			t.Errorf("%q from %d: got %d, want %d", c.prog, c.acc, got, c.want)
		}
	}
}

func TestPart1Example(t *testing.T) {
	if got := Part1(Parse([]byte(example))); got != 3545 {
		t.Errorf("part1 example: got %d, want 3545", got)
	}
}

func TestPart2Example(t *testing.T) {
	in := Parse([]byte(example))
	if got := Part2(in); got != 40 {
		t.Errorf("part2 example: got %d, want 40", got)
	}
	listed := "412, 415, 416, 421, 422, 423, 424, 429, 430, 433, 438, 441, 442, 447, " +
		"448, 449, 450, 455, 456, 459, 460, 463, 464, 469, 470, 471, 472, 477, " +
		"478, 481, 486, 489, 490, 495, 496, 497, 498, 503, 504, 507"
	var vals []string
	for _, iv := range Preimages(in, item) {
		for v := iv.lo; v <= iv.hi; v++ {
			vals = append(vals, strconv.FormatInt(v, 10))
		}
	}
	if got := strings.Join(vals, ", "); got != listed {
		t.Errorf("part2 example locations: got %s", got)
	}
	count := 0
	for a := int64(-100_000); a <= 100_000; a++ {
		if Run(in, a) == item {
			count++
		}
	}
	if count != 40 {
		t.Errorf("brute force: got %d, want 40", count)
	}
}

func TestRandomPrograms(t *testing.T) {
	rng := rand.New(rand.NewSource(12345))
	scales := []int64{3, 7, 40, 3000}
	for trial := 0; trial < 300; trial++ {
		scale := scales[rng.Intn(4)]
		r := func() int64 { return rng.Int63n(2*scale+1) - scale }
		var sb strings.Builder
		n := 1 + rng.Intn(14)
		for i := 0; i < n; i++ {
			if rng.Intn(2) == 0 {
				fmt.Fprintf(&sb, "acc = acc + %d", r())
			} else {
				fmt.Fprintf(&sb, "acc = %d - acc", r())
			}
			if rng.Intn(3) != 0 {
				c := "<"
				if rng.Intn(2) == 0 {
					c = ">"
				}
				fmt.Fprintf(&sb, " if acc %s %d", c, r())
			}
			sb.WriteString("\n")
		}
		in := Parse([]byte(sb.String()))
		if !in.ok {
			t.Fatalf("parse failed:\n%s", sb.String())
		}
		fast := Preimages(in, item)
		generic := propagateGeneric(in.program, item)
		if fmt.Sprint(fast) != fmt.Sprint(generic) {
			t.Fatalf("fast != generic:\n%s\n%v\n%v", sb.String(), fast, generic)
		}
		var want int64
		for a := int64(-200_000); a <= 200_000; a++ {
			if Run(in, a) == item {
				want++
			}
		}
		if got := Part2(in); got != want {
			t.Fatalf("random program: got %d, brute force %d\n%s", got, want, sb.String())
		}
	}
}
