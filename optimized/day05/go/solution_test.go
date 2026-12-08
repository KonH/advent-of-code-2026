package main

import "testing"

const example = "[9] [*9] [/2] [1->9] [oct] [bksp]\n"

func TestButtons(t *testing.T) {
	for _, tc := range []struct {
		b       string
		v, want int64
	}{
		{"[3]", 0, 3}, {"[3]", 3, 33}, {"[*11]", 123, 1353}, {"[/7]", 118, 16}, {"[1->8]", 101, 808},
		{"[0->8]", 0, 8}, {"[oct]", 123, 173}, {"[bksp]", 26, 2}, {"[1->0]", 10, 0}, {"[12->3]", 1212, 33},
	} {
		if got := press(&Parse([]byte(tc.b))[0], tc.v); got != tc.want {
			t.Errorf("%s on %d = %d, want %d", tc.b, tc.v, got, tc.want)
		}
	}
}

func TestExamples(t *testing.T) {
	in := Parse([]byte(example))
	if _, n := depth(in, 3); n != 22 {
		t.Errorf("reachable = %d", n)
	}
	if got := Part1(in); got != 4268 {
		t.Errorf("Part1 = %d", got)
	}
	if got := Part2(in); got != 35332647 {
		t.Errorf("Part2 = %d", got)
	}
}

func TestLayerMatchesPress(t *testing.T) {
	layer := make([]uint32, 10000)
	for i := range layer {
		layer[i] = uint32(i)
	}
	out := make([]uint32, 10001)
	for _, b := range Parse([]byte("[7] [*3] [/7] [3->5] [0->9] [oct] [bksp] [12]")) {
		applyLayer(&b, layer, out)
		for v := range 10000 {
			if want := clampW(press(&b, int64(v))); out[v] != want {
				t.Fatalf("op %d on %d: %d, want %d", b.op, v, out[v], want)
			}
		}
	}
}
