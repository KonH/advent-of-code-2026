package main

import (
	"fmt"
	"math/rand/v2"
	"strings"
	"testing"
)

const example = `Room "T":

92tt9
2929t
TTt2T
ttt29
99t9t

##.##
##..#
..#..
#...#
##.##


Room "t":

t9tt9
9t2tt
t9t9t
tt22t
9tt29

##.##
##..#
..#..
#..##
##.##


Room "9":

92229
ttt9t
t2ttt
t9t29
9tt9t

##.##
###.#
..#..
#.###
##.##


Room "2":

92299
222t2
222t2
9t222
29229

##.##
#..##
..#..
##..#
##.##
`

func TestExample(t *testing.T) {
	in := Parse([]byte(example))
	// 25x25 .. 3125x3125: checked by a plain BFS over the expanded map in the baseline Go tests
	for k, want := range []int64{40, 222, 1168, 6006} {
		if got := Solve(in, k); got != want {
			t.Errorf("%d expansions: got %d, want %d", k, got, want)
		}
	}
	if got := Part1(in); got != 19472200 {
		t.Errorf("part1: got %d, want 19472200", got)
	}
	if got := SolveReference(in, expansions); got != 19472200 {
		t.Errorf("reference: got %d, want 19472200", got)
	}
}

// Random workshops (doorways open, interior floor with probability p) against the baseline algorithm.
func TestRandomAgainstReference(t *testing.T) {
	rng := rand.New(rand.NewPCG(12, 12))
	const alphabet = "TabcdefgXYZ"
	for trial := 0; trial < 300; trial++ {
		rc, n := 1+trial%5, 3+2*(trial%4)
		p := 0.45 + 0.08*float64(trial%7)
		m := n / 2
		var sb strings.Builder
		for r := 0; r < rc; r++ {
			fmt.Fprintf(&sb, "Room %q:\n\n", string(alphabet[r]))
			for i := 0; i < n; i++ {
				for j := 0; j < n; j++ {
					sb.WriteByte(alphabet[rng.IntN(rc)])
				}
				sb.WriteByte('\n')
			}
			sb.WriteByte('\n')
			for i := 0; i < n; i++ {
				for j := 0; j < n; j++ {
					border := i == 0 || i == n-1 || j == 0 || j == n-1
					door := (i == 0 || i == n-1) && j == m || (j == 0 || j == n-1) && i == m
					if door || !border && rng.Float64() < p {
						sb.WriteByte('.')
					} else {
						sb.WriteByte('#')
					}
				}
				sb.WriteByte('\n')
			}
			sb.WriteString("\n\n")
		}
		in := Parse([]byte(sb.String()))
		maxLevel := 4
		if n <= 5 {
			maxLevel = 8
		}
		for k := 0; k <= maxLevel; k++ {
			if got, want := Solve(in, k), SolveReference(in, k); got != want {
				t.Fatalf("trial %d level %d: got %d, want %d", trial, k, got, want)
			}
		}
	}
}
