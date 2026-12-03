package main

import "testing"

// Example from the puzzle statement: most common IDs are 76, 57 and 43;
// least common IDs are 45, 78 and 55.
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

// IDs past maxDense must take the map fallback and still pick the same three.
func TestWideIDsFallback(t *testing.T) {
	// Three IDs well above maxDense, with frequencies 3, 2, 1; product of the
	// most frequent three is the product of all three.
	ids := Input{1_100_000, 1_100_000, 1_100_000, 2_200_000, 2_200_000, 2_300_000}
	const want = int64(1_100_000) * 2_200_000 * 2_300_000
	if got := Part1(ids); got != want {
		t.Fatalf("Part1(wide) = %d, want %d", got, want)
	}
	if got := Part2(ids); got != want {
		t.Fatalf("Part2(wide) = %d, want %d", got, want)
	}
}

func TestParseSkipsWhitespace(t *testing.T) {
	got := Parse("  10\n20\r\n30\n")
	want := Input{10, 20, 30}
	if len(got) != len(want) {
		t.Fatalf("Parse len = %d, want %d", len(got), len(want))
	}
	for i := range want {
		if got[i] != want[i] {
			t.Fatalf("Parse[%d] = %d, want %d", i, got[i], want[i])
		}
	}
}
