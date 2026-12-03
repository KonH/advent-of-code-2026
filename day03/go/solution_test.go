package main

import (
	"math/rand/v2"
	"strings"
	"testing"
)

// Small maps from the puzzle statement (rows joined with '/') and their square counts.
var part1Examples = map[string]int64{
	"#...#/...../...../...../#...#":                           1,
	".#..#/...../...../.#..#/.....":                           1,
	"...../...../.##../.##../.....":                           1,
	"#.###/.##.#/##.##/.#.#./.##.#":                           1,
	"#..#/.##./.##./#..#":                                     2,
	"#...#/...../..#.#/...../#.#.#":                           2,
	"#...#../......./..#...#/......./#...#../......./..#...#": 2,
	".##../.##.#/...../#.##./..##.":                           2,
	"#.#.#/...../#.#.#/...../#.#.#":                           5,
	"#####/#####/#####/#####/#####":                           30,
}

var part2Examples = map[string]int64{
	"#...#/...../...../...../#...#":                           1,
	".#.../....#/...../#..../...#.":                           1,
	"..#../...../#...#/...../..#..":                           1,
	"....#../......./#....../......./......#/......./..#....": 1,
	"#..#..#/......./......./#..#..#/......./......./#..#..#": 6,
	"..#..../....#../.#....#/...#.../#....#./..#..../....#..": 6,
	"#.###/.##.#/##.##/.#.#./.##.#":                           5,
	"#######/#######/#######/#######/#######/#######/#######": 196,
}

func grid(s string) string { return strings.ReplaceAll(s, "/", "\n") }

func TestPart1Examples(t *testing.T) {
	for m, want := range part1Examples {
		if got := Part1(Parse(grid(m))); got != want {
			t.Errorf("Part1(%s) = %d, want %d", m, got, want)
		}
	}
}

func TestPart2Examples(t *testing.T) {
	for m, want := range part2Examples {
		if got := Part2(Parse(grid(m))); got != want {
			t.Errorf("Part2(%s) = %d, want %d", m, got, want)
		}
	}
}

// bruteForceRotated checks every ordered pair of trees as the edge (dx >= 1, dy >= 0) of a square.
func bruteForceRotated(lines []string) int64 {
	tree := func(r, c int) bool {
		return r >= 0 && r < len(lines) && c >= 0 && c < len(lines[r]) && lines[r][c] == '#'
	}
	var n int64
	for r := range lines {
		for c := range len(lines[r]) {
			for dy := 0; dy < len(lines); dy++ {
				for dx := 1; dx < len(lines[r]); dx++ {
					if tree(r, c) && tree(r+dy, c+dx) && tree(r+dx+dy, c+dx-dy) && tree(r+dx, c-dy) {
						n++
					}
				}
			}
		}
	}
	return n
}

// bruteForce is the obvious O(H*W^2) reference used to cross-check the bit-set version on wide maps.
func bruteForce(lines []string) int64 {
	var n int64
	for r := range lines {
		for c1 := range len(lines[r]) {
			for c2 := c1 + 1; c2 < len(lines[r]); c2++ {
				s := c2 - c1
				if r+s < len(lines) && lines[r][c1] == '#' && lines[r][c2] == '#' &&
					lines[r+s][c1] == '#' && lines[r+s][c2] == '#' {
					n++
				}
			}
		}
	}
	return n
}

func TestRandomMapsAgainstBruteForce(t *testing.T) {
	rng := rand.New(rand.NewPCG(1, 2))
	for range 40 {
		h, w := 5+rng.IntN(150), 5+rng.IntN(150)
		lines := make([]string, h)
		for r := range lines {
			b := make([]byte, w)
			for c := range b {
				b[c] = ".#"[rng.IntN(2)]
			}
			lines[r] = string(b)
		}
		in := Parse(strings.Join(lines, "\n"))
		if got, want := Part1(in), bruteForce(lines); got != want {
			t.Fatalf("Part1 = %d, brute force = %d (h=%d w=%d)", got, want, h, w)
		}
		if h < 70 && w < 70 { // the rotated brute force is O(H^2 W^2)
			if got, want := Part2(in), bruteForceRotated(lines); got != want {
				t.Fatalf("Part2 = %d, brute force = %d (h=%d w=%d)", got, want, h, w)
			}
		}
	}
}
