package main

import "testing"

const example = "7-8\n6-9,8\n1-4,6\n5-7,6,2\n9-2,4\n3-1\n8-3\n"

func TestUntangleExample(t *testing.T) {
	g := Untangle(Parse(example))
	// The example square up to rotation/reflection: 4-9-2 / 1-6-5 / 3-8-7. Every wire must join grid neighbours.
	in := Parse(example)
	pos := map[int][2]int{}
	for r := range g.Size {
		for c := range g.Size {
			pos[g.At(r, c)] = [2]int{r, c}
		}
	}
	for _, a := range in.IDs {
		for _, b := range in.Adjacent[a] {
			pa, pb := pos[a], pos[b]
			if d := abs(pa[0]-pb[0]) + abs(pa[1]-pb[1]); d != 1 {
				t.Fatalf("wire %d-%d spans %d cells", a, b, d)
			}
		}
	}
}

func abs(x int) int { return max(x, -x) }

func TestPart1Example(t *testing.T) {
	if got := Part1(Parse(example)); got != 6 {
		t.Fatalf("Part1 = %d, want 6", got)
	}
}

func TestPart2Example(t *testing.T) {
	in := Parse(example)
	if x, y := Place(in, []Anchor{{1, 11, 20}, {2, 10, 22}, {3, 12, 20}}, 7); x != 12 || y != 22 {
		t.Fatalf("Place = %d,%d, want 12,22", x, y)
	}
	if x, y := Place(in, []Anchor{{1, 22, 40}, {2, 20, 44}, {3, 24, 40}}, 7); x != 24 || y != 44 {
		t.Fatalf("Place (spacing 2) = %d,%d, want 24,44", x, y)
	}
}
