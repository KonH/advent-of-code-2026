package main

import (
	"math/rand"
	"strconv"
	"strings"
	"testing"
)

const example = "7-8\n6-9,8\n1-4,6\n5-7,6,2\n9-2,4\n3-1\n8-3\n"

func TestExamples(t *testing.T) {
	g := Parse([]byte(example))
	if g.Lights != 9 || Part1(g) != 6 {
		t.Fatalf("lights %d part1 %d", g.Lights, Part1(g))
	}
	if x, y := place(g, []Anchor{{1, 11, 20}, {2, 10, 22}, {3, 12, 20}}, 7); x != 12 || y != 22 {
		t.Fatalf("place %d,%d", x, y)
	}
	if x, y := place(g, []Anchor{{1, 22, 40}, {2, 20, 44}, {3, 24, 40}}, 7); x != 24 || y != 44 {
		t.Fatalf("place spacing 2: %d,%d", x, y)
	}
	if Parse([]byte("1-2\n2-1\n3-1,4\n4-2\n")).Lights != 4 {
		t.Fatal("duplicates")
	}
}

func TestRandomGrids(t *testing.T) {
	rng := rand.New(rand.NewSource(6))
	for trial := 0; trial < 200; trial++ {
		n := 3 + 2*rng.Intn(12)
		ids := rng.Perm(3000)[:n*n]
		at := func(r, c int) int { return ids[r*n+c] + 1 }
		wires := make([][]int, n*n)
		wire := func(i, j int) {
			if rng.Intn(2) == 1 {
				i, j = j, i
			}
			wires[i] = append(wires[i], j)
			if rng.Intn(10) == 0 {
				wires[j] = append(wires[j], i)
			}
		}
		for r := 0; r < n; r++ {
			for c := 0; c < n; c++ {
				if c+1 < n {
					wire(r*n+c, r*n+c+1)
				}
				if r+1 < n {
					wire(r*n+c, (r+1)*n+c)
				}
			}
		}
		var sb strings.Builder
		for _, i := range rng.Perm(n * n) {
			if len(wires[i]) == 0 {
				continue
			}
			parts := make([]string, len(wires[i]))
			for k, j := range wires[i] {
				parts[k] = strconv.Itoa(ids[j] + 1)
			}
			sb.WriteString(strconv.Itoa(ids[i]+1) + "-" + strings.Join(parts, ",") + "\n")
		}
		g := Parse([]byte(sb.String()))
		if g.Lights != n*n || Part1(g) != int64(at(n/2, n/2)) {
			t.Fatalf("trial %d: lights %d centre %d want %d", trial, g.Lights, Part1(g), at(n/2, n/2))
		}
		sw := rng.Intn(2) == 1
		sx, sy, sp := int64(1-2*rng.Intn(2)), int64(1-2*rng.Intn(2)), int64(1+rng.Intn(5))
		plane := func(r, c int) (int64, int64) {
			a, b := int64(r), int64(c)
			if sw {
				a, b = b, a
			}
			return 100 + sp*sx*a, 200 + sp*sy*b
		}
		r0, c0, r1, c1, r2, c2 := rng.Intn(n), rng.Intn(n), rng.Intn(n), rng.Intn(n), rng.Intn(n), rng.Intn(n)
		if (r0 == r1 && c0 == c1) || (r0-r1)*(c0-c2) == (r0-r2)*(c0-c1) {
			continue
		}
		mk := func(r, c int) Anchor { x, y := plane(r, c); return Anchor{at(r, c), x, y} }
		rt, ct := rng.Intn(n), rng.Intn(n)
		x, y := place(g, []Anchor{mk(r0, c0), mk(r1, c1), mk(r2, c2)}, at(rt, ct))
		if wx, wy := plane(rt, ct); x != wx || y != wy {
			t.Fatalf("trial %d: placed %d,%d want %d,%d", trial, x, y, wx, wy)
		}
	}
}
