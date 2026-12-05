package main

import "testing"

const example = "[9] [*9] [/2] [1->9] [oct] [bksp]\n"

func TestButtons(t *testing.T) {
	cases := []struct {
		button   string
		from, to int64
	}{
		{"[3]", 0, 3}, {"[3]", 3, 33}, {"[*11]", 0, 0}, {"[*11]", 123, 1353}, {"[/7]", 118, 16}, {"[/7]", 16, 2},
		{"[1->8]", 101, 808}, {"[0->8]", 0, 8}, {"[oct]", 123, 173}, {"[oct]", 173, 255},
		{"[bksp]", 26, 2}, {"[bksp]", 2, 0}, {"[bksp]", 0, 0},
	}
	for _, c := range cases {
		if got := Parse(c.button)[0].Press(c.from); got != c.to {
			t.Errorf("%s on %d = %d, want %d", c.button, c.from, got, c.to)
		}
	}
}

func TestPart1Example(t *testing.T) {
	if n := len(Reachable(Parse(example), 3)); n != 22 {
		t.Errorf("reachable count = %d, want 22", n)
	}
	if got := Part1(Parse(example)); got != 4268 {
		t.Fatalf("Part1 = %d, want 4268", got)
	}
}

func TestPart2Example(t *testing.T) {
	if got := Part2(Parse(example)); got != 35332647 {
		t.Fatalf("Part2 = %d, want 35332647", got)
	}
}

// TestPart2LimitedBFS cross-checks Part2 against the unbounded-press BFS of part 1 with the screen limit applied
// by hand: values above the limit are dropped, so after enough presses the two must agree.
func TestPart2LimitedBFS(t *testing.T) {
	in := Parse(example)
	seen := map[int64]bool{0: true}
	frontier := []int64{0}
	for len(frontier) > 0 {
		var next []int64
		for _, v := range frontier {
			for _, b := range in {
				if w := b.Press(v); w <= ScreenLimit && !seen[w] {
					seen[w] = true
					next = append(next, w)
				}
			}
		}
		frontier = next
	}
	var want int64
	for v := range seen {
		want += v
	}
	if got := Part2(in); got != want {
		t.Fatalf("Part2 = %d, BFS = %d", got, want)
	}
}
