package main

import (
	"fmt"
	"math/rand"
	"strings"
	"testing"
)

const example = "A is at 10606,13707\nB is +17,-161 from A\nC is -91,+60 from D\nE is at 10379,13888\n" +
	"G is +0,-0 from H\nSHOVEL is between F and C\nF is at 9960,13817\nD is between E and B\n"
const backwards = "M is between P and Q\nP is +2,+0 from Q\nM is at 5,5\nX is -1,+3 from Q\nZ is between X and UNKNOWN\n"

func TestExamples(t *testing.T) {
	m := Parse([]byte(example))
	pos, ok := Resolve(m)
	if b := m.Find("B"); !ok[b] || pos[b] != (Point{10623, 13546}) {
		t.Fatal("B")
	}
	if !ok[m.Find("D")] || ok[m.Find("G")] {
		t.Fatal("D/G")
	}
	if got := Part1(m); got != "10185,13797" {
		t.Fatal(got)
	}
	for _, nm := range []string{"A", "B", "C", "D", "E", "F", "G", "H", "SHOVEL"} {
		id := m.Find(nm)
		p, s := Solve(m, id)
		if s != ok[id] || (s && p != pos[id]) {
			t.Fatal("solver disagrees on", nm)
		}
	}
	back := Parse([]byte(backwards))
	if _, ok := Resolve(back); ok[back.Find("X")] {
		t.Fatal("forward placed X")
	}
	if got := Part2(back); got != "3,8" {
		t.Fatal(got)
	}
	if _, s := Solve(back, back.Find("Z")); s {
		t.Fatal("Z placed")
	}
	lng := Parse([]byte("ABCDEFGHIJKLM is at 1,2\nABCDEFGHI is +2,+2 from ABCDEFGHIJKLM\nX is between ABCDEFGHI and ABCDEFGHIJKLM\n"))
	if got := Part2(lng); got != "2,3" {
		t.Fatal(got)
	}
}

func name(i int) string {
	s := ""
	for v := i + 1; v > 0; v = (v - 1) / 26 {
		s = string(rune('A'+(v-1)%26)) + s
	}
	return s
}

func TestRandomManuals(t *testing.T) {
	rng := rand.New(rand.NewSource(7))
	for trial := 0; trial < 300; trial++ {
		n := 5 + rng.Intn(120)
		all := make([]Point, n)
		for i := range all {
			all[i] = Point{int64(rng.Intn(2000) * 2), int64(rng.Intn(2000) * 2)}
		}
		var sb strings.Builder
		rules := n + rng.Intn(n)
		for k := 0; k < rules; k++ {
			tt := rng.Intn(len(all))
			switch kind := rng.Intn(10); {
			case kind == 0:
				fmt.Fprintf(&sb, "%s is at %d,%d\n", name(tt), all[tt].X, all[tt].Y)
			case kind < 5:
				a := rng.Intn(len(all))
				fmt.Fprintf(&sb, "%s is %+d,%+d from %s\n", name(tt), all[tt].X-all[a].X, all[tt].Y-all[a].Y, name(a))
			default:
				a, b := rng.Intn(len(all)), rng.Intn(len(all))
				if (all[a].X+all[b].X)%2 != 0 || (all[a].Y+all[b].Y)%2 != 0 {
					continue
				}
				all = append(all, Point{(all[a].X + all[b].X) / 2, (all[a].Y + all[b].Y) / 2})
				fmt.Fprintf(&sb, "%s is between %s and %s\n", name(len(all)-1), name(a), name(b))
			}
		}
		g := Parse([]byte(sb.String()))
		pos, ok := Resolve(g)
		for i, want := range all {
			id := g.Find(name(i))
			if id < 0 {
				continue
			}
			s, sok := Solve(g, id)
			if ok[id] && (pos[id] != want || !sok) {
				t.Fatalf("trial %d: forward/solver mismatch for %s", trial, name(i))
			}
			if sok && s != want {
				t.Fatalf("trial %d: solver wrong for %s", trial, name(i))
			}
		}
	}
}
