package main

import (
	"strings"
	"testing"
)

func grid(m string) Input { return Parse([]byte(strings.ReplaceAll(m, "/", "\n"))) }

func TestPart1Examples(t *testing.T) {
	for m, want := range map[string]int64{
		"#...#/...../...../...../#...#": 1, ".#..#/...../...../.#..#/.....": 1, "#..#/.##./.##./#..#": 2,
		"#...#../......./..#...#/......./#...#../......./..#...#": 2,
		"#.#.#/...../#.#.#/...../#.#.#": 5, "#####/#####/#####/#####/#####": 30,
	} {
		if got := Part1(grid(m)); got != want {
			t.Errorf("Part1(%s) = %d, want %d", m, got, want)
		}
	}
}

func TestPart2Examples(t *testing.T) {
	for m, want := range map[string]int64{
		"#...#/...../...../...../#...#": 1, ".#.../....#/...../#..../...#.": 1,
		"....#../......./#....../......./......#/......./..#....":         1,
		"#..#..#/......./......./#..#..#/......./......./#..#..#":         6,
		"..#..../....#../.#....#/...#.../#....#./..#..../....#..":         6,
		"#.###/.##.#/##.##/.#.#./.##.#":                                   5,
		"#######/#######/#######/#######/#######/#######/#######":         196,
	} {
		if got := Part2(grid(m)); got != want {
			t.Errorf("Part2(%s) = %d, want %d", m, got, want)
		}
	}
}

func TestFullGrid(t *testing.T) {
	const n = 150
	in := Parse([]byte(strings.Repeat(strings.Repeat("#", n)+"\n", n)))
	var want1, want2 int64
	for s := int64(1); s < n; s++ {
		want1 += (n - s) * (n - s)
		want2 += (n - s) * (n - s) * s
	}
	if got := Part1(in); got != want1 {
		t.Errorf("Part1 = %d, want %d", got, want1)
	}
	if got := Part2(in); got != want2 {
		t.Errorf("Part2 = %d, want %d", got, want2)
	}
}
