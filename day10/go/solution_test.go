package main

import (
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

func TestRegionCosts(t *testing.T) {
	var got []int
	for _, reg := range Parse(example) {
		got = append(got, RegionCost(reg))
	}
	if want := []int{28, 36, 48}; !slices.Equal(got, want) {
		t.Fatalf("got %v, want %v", got, want)
	}
}

func TestPart1Example(t *testing.T) {
	if got := Part1(Parse(example)); got != 48384 {
		t.Fatalf("got %d, want 48384", got)
	}
}

func TestBroadcastCosts(t *testing.T) {
	var got []int
	for _, reg := range Parse(example) {
		c, err := BroadcastCost(reg)
		if err != nil {
			t.Fatal(err)
		}
		got = append(got, c)
	}
	if want := []int{21, 16, 34}; !slices.Equal(got, want) {
		t.Fatalf("got %v, want %v", got, want)
	}
}

func TestPart2Example(t *testing.T) {
	if got := Part2(Parse(example)); got != 21*16*34 {
		t.Fatalf("got %d, want %d", got, 21*16*34)
	}
}
