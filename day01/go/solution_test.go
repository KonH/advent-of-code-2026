package main

import "testing"

// Example from the puzzle statement: most common IDs are 76, 57 and 43.
const example = "57\n57\n55\n57\n76\n78\n57\n45\n43\n78\n43\n76\n43\n78\n57\n45\n57\n76\n43\n43\n76\n"

func TestPart1Example(t *testing.T) {
	if got := Part1(Parse(example)); got != 186276 {
		t.Fatalf("Part1(example) = %d, want 186276", got)
	}
}

func TestPart2Example(t *testing.T) {
	if got := Part2(Parse(example)); got != 193050 {
		t.Fatalf("Part2(example) = %d, want 193050", got)
	}
}

func BenchmarkPart1(b *testing.B) {
	in := Parse(example)
	for b.Loop() {
		Part1(in)
	}
}
