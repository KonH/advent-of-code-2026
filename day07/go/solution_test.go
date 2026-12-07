package main

import "testing"

const example = `A is at 10606,13707
B is +17,-161 from A
C is -91,+60 from D
E is at 10379,13888
G is +0,-0 from H
SHOVEL is between F and C
F is at 9960,13817
D is between E and B
`

func TestResolveExample(t *testing.T) {
	in := Parse(example)
	pos, known := Resolve(in)
	for name, want := range map[string]Point{"B": {10623, 13546}, "D": {10501, 13717}, "C": {10410, 13777}} {
		if id := in.IDs[name]; !known[id] || pos[id] != want {
			t.Errorf("%s = %v (known %v), want %v", name, pos[id], known[id], want)
		}
	}
	if known[in.IDs["G"]] {
		t.Errorf("G depends on the undefined H and must stay unknown")
	}
}

func TestPart1Example(t *testing.T) {
	if got := Part1(Parse(example)); got != "10185,13797" {
		t.Fatalf("Part1 = %s, want 10185,13797", got)
	}
}

// Not from the statement: X needs reasoning "backwards" (M is known, so its halves P and Q, whose difference is known,
// can be located, and X hangs off Q). The forward-only resolver of part 1 cannot do this.
const backwards = `M is between P and Q
P is +2,+0 from Q
M is at 5,5
X is -1,+3 from Q
Z is between X and UNKNOWN
`

func TestSolverAgreesWithResolver(t *testing.T) {
	in := Parse(example)
	pos, known := Resolve(in)
	solved := SolveAll(in)
	for name, id := range in.IDs {
		s, ok := solved[id]
		if ok != known[id] || ok && (s[0] != Frac{pos[id].X, 1} || s[1] != Frac{pos[id].Y, 1}) {
			t.Errorf("%s: solver %v (%v), resolver %v (%v)", name, s, ok, pos[id], known[id])
		}
	}
}

func TestPart2Backwards(t *testing.T) {
	in := Parse(backwards)
	if _, known := Resolve(in); known[in.IDs["X"]] {
		t.Errorf("the forward resolver should not place X")
	}
	if got := Part2(in); got != "3,8" {
		t.Fatalf("Part2 = %s, want 3,8", got)
	}
	if _, ok := SolveAll(in)[in.IDs["Z"]]; ok {
		t.Errorf("Z depends on an undefined name and must stay unknown")
	}
}
