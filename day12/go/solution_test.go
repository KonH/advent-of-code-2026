package main

import "testing"

const example = `Room "T":

92tt9
2929t
TTt2T
ttt29
99t9t

##.##
##..#
..#..
#...#
##.##


Room "t":

t9tt9
9t2tt
t9t9t
tt22t
9tt29

##.##
##..#
..#..
#..##
##.##


Room "9":

92229
ttt9t
t2ttt
t9t29
9tt9t

##.##
###.#
..#..
#.###
##.##


Room "2":

92299
222t2
222t2
9t222
29229

##.##
#..##
..#..
##..#
##.##
`

func TestNoExpansion(t *testing.T) {
	if got := Solve(Parse(example), 0); got != 40 {
		t.Fatalf("got %d, want 40", got)
	}
}

func TestPart1Example(t *testing.T) {
	if got := Part1(Parse(example)); got != 19472200 {
		t.Fatalf("got %d, want 19472200", got)
	}
}

// bruteForce expands the map cell by cell and runs a plain BFS from the left column to the right column.
func bruteForce(in Input, expansions int) int64 {
	names := in[root].Names
	for range expansions {
		n, sub := len(names), len(in[root].Names)
		next := make([][]byte, n*sub)
		for y := range next {
			next[y] = make([]byte, n*sub)
		}
		for y := range n {
			for x := range n {
				r := in[names[y][x]].Names
				for a := range sub {
					for b := range sub {
						next[y*sub+a][x*sub+b] = r[a][b]
					}
				}
			}
		}
		names = names[:0:0]
		for _, row := range next {
			names = append(names, string(row))
		}
	}
	k := len(in[root].Names)
	w := len(names) * k
	open := make([]bool, w*w)
	for y := range w {
		for x := range w {
			open[y*w+x] = in[names[y/k][x/k]].Walls[y%k][x%k] == '.'
		}
	}
	dist := make([]int64, w*w)
	var queue []int
	for i := range dist {
		dist[i] = -1
	}
	for y := range w {
		if open[y*w] {
			dist[y*w] = 0
			queue = append(queue, y*w)
		}
	}
	for len(queue) > 0 {
		c := queue[0]
		queue = queue[1:]
		y, x := c/w, c%w
		if x == w-1 {
			return dist[c]
		}
		for _, d := range [4][2]int{{1, 0}, {-1, 0}, {0, 1}, {0, -1}} {
			ny, nx := y+d[0], x+d[1]
			if ny >= 0 && ny < w && nx >= 0 && nx < w && open[ny*w+nx] && dist[ny*w+nx] < 0 {
				dist[ny*w+nx] = dist[c] + 1
				queue = append(queue, ny*w+nx)
			}
		}
	}
	return -1
}

func TestMatchesBruteForce(t *testing.T) {
	in := Parse(example)
	for e, want := range []int64{40, 222, 1168, 6006} {
		if brute := bruteForce(in, e); brute != want {
			t.Fatalf("brute force, %d expansions: got %d, want %d", e, brute, want)
		}
		if got := Solve(in, e); got != want {
			t.Fatalf("Solve, %d expansions: got %d, want %d", e, got, want)
		}
	}
}
