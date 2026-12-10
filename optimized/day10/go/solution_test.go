package main

import (
	"bytes"
	"slices"
	"testing"
)

const example = `###################
#@#...#@....#@....#
#.#.#.#.###.#.#####
#...#.#.#.#.#.#...#
#.#####.#.#.#.#.#.#
#....S#...#S#...#S#
###################

#########################
#@..#.#@....#@..#.#@....#
#.###.#.#####.#.#.#####.#
#.....#.#...#.#.#.#.#...#
#####.#.#.###.###.#.#.###
#....S#....S#....S#....S#
#########################

#########################
#@..#...#@....#.#@......#
#.#.#.#.#.#####.#.#.#####
#.#...#.#.#.....#.#.....#
#.#######.#.###.#.#####.#
#...#...#.#...#.#.#...#.#
#.#.#.###.###.#.#.###.#.#
#.#....S#.....#S#...#..S#
#########################
`

func TestPart1Example(t *testing.T) {
	in := Parse([]byte(example))
	var fast, generic []int64
	for i := range in {
		fast = append(fast, RegionCost(&in[i]))
		generic = append(generic, RegionCostGeneric(&in[i]))
	}
	if want := []int64{28, 36, 48}; !slices.Equal(fast, want) || !slices.Equal(generic, want) {
		t.Fatalf("got %v / %v, want %v", fast, generic, want)
	}
	if got := Part1(in); got != 48384 {
		t.Fatalf("part 1: got %d", got)
	}
	crlf := bytes.ReplaceAll([]byte(example), []byte("\n"), []byte("\r\n"))
	if got := Part1(Parse(crlf)); got != 48384 {
		t.Fatalf("CRLF part 1: got %d", got)
	}
	shared := Parse([]byte("#######\n#@.@.S#\n#S#####\n#######\n"))
	if got := RegionCost(&shared[0]); got != 3 {
		t.Fatalf("shared maze: got %d", got)
	}
}

func TestPart2Example(t *testing.T) {
	in := Parse([]byte(example))
	want := []int64{21, 16, 34}
	for i := range in {
		if got := BroadcastCost(&in[i], true); got != want[i] {
			t.Fatalf("region %d exact: got %d", i, got)
		}
		if got := BroadcastCost(&in[i], false); got != want[i] {
			t.Fatalf("region %d SCS: got %d", i, got)
		}
		if got := BroadcastCostGeneric(&in[i]); got != want[i] {
			t.Fatalf("region %d generic: got %d", i, got)
		}
	}
	if got := Part2(in); got != 21*16*34 {
		t.Fatalf("part 2: got %d", got)
	}
}
