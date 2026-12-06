package main

import (
	"math"
	"slices"
	"strconv"
	"strings"
)

// Input is the wiring manual as an undirected graph: Adjacent[id] lists the neighbours of light id (nil for
// unused ids), IDs holds every light id that occurs, in first-seen order.
type Input struct {
	Adjacent [][]int
	IDs      []int
}

// Grid is the untangled square: Cells[row*Size+col] is the light id at that position.
type Grid struct {
	Size  int
	Cells []int
}

// At returns the light id at (row, col).
func (g Grid) At(row, col int) int { return g.Cells[row*g.Size+col] }

// Parse reads lines "7-8" / "5-7,6,2": a light id, a dash, and the ids it is wired to (both directions).
func Parse(text string) Input {
	type edge struct{ a, b int }
	var edges []edge
	maxID := 0
	for line := range strings.Lines(text) {
		head, tail, ok := strings.Cut(strings.TrimSpace(line), "-")
		if !ok {
			continue
		}
		a, _ := strconv.Atoi(head)
		maxID = max(maxID, a)
		for part := range strings.SplitSeq(tail, ",") {
			b, _ := strconv.Atoi(part)
			maxID = max(maxID, b)
			edges = append(edges, edge{a, b})
		}
	}
	in := Input{Adjacent: make([][]int, maxID+1)}
	link := func(from, to int) {
		if in.Adjacent[from] == nil {
			in.IDs = append(in.IDs, from)
		}
		if !slices.Contains(in.Adjacent[from], to) {
			in.Adjacent[from] = append(in.Adjacent[from], to)
		}
	}
	for _, e := range edges {
		link(e.a, e.b)
		link(e.b, e.a)
	}
	return in
}

// Distances is a breadth-first search: the number of wires between start and every light (-1 = unreachable).
func Distances(in Input, start int) []int {
	dist := make([]int, len(in.Adjacent))
	for i := range dist {
		dist[i] = -1
	}
	dist[start] = 0
	queue := []int{start}
	for len(queue) > 0 {
		v := queue[0]
		queue = queue[1:]
		for _, w := range in.Adjacent[v] {
			if dist[w] < 0 {
				dist[w] = dist[v] + 1
				queue = append(queue, w)
			}
		}
	}
	return dist
}

// Untangle lays the graph out as its square. Corners are the only lights with two wires; graph distance from a
// corner is the Manhattan distance, so with corner A at (0, 0) and an adjacent corner B at (0, n-1):
// dA = r + c and dB = r + (n-1-c), which gives r and c of every light.
func Untangle(in Input) Grid {
	n := int(math.Round(math.Sqrt(float64(len(in.IDs)))))
	isCorner := func(id int) bool { return len(in.Adjacent[id]) == 2 }
	cornerA := in.IDs[slices.IndexFunc(in.IDs, isCorner)]
	fromA := Distances(in, cornerA)
	cornerB := in.IDs[slices.IndexFunc(in.IDs, func(id int) bool { return isCorner(id) && fromA[id] == n-1 })]
	fromB := Distances(in, cornerB)
	g := Grid{Size: n, Cells: make([]int, n*n)}
	for _, id := range in.IDs {
		row := (fromA[id] + fromB[id] - (n - 1)) / 2
		col := (fromA[id] - fromB[id] + (n - 1)) / 2
		g.Cells[row*n+col] = id
	}
	return g
}

// Part1 returns the id of the light in the exact middle of the square.
func Part1(in Input) int64 {
	g := Untangle(in)
	return int64(g.At(g.Size/2, g.Size/2))
}

// Anchor is a light that must end up at the given coordinates.
type Anchor struct {
	ID   int
	X, Y int
}

// Anchors: part 2 puts lights 1, 2 and 3 on these coordinates (from the puzzle statement).
var Anchors = []Anchor{{1, 47, 30}, {2, 29, 59}, {3, 56, 35}}

// TargetID is the light whose coordinates part 2 asks for.
const TargetID = 2026

// Orientation is one of the eight rotations/reflections of the square: it maps a grid offset (dRow, dCol) to
// (dx, dy), optionally swapping the axes and flipping each sign.
type Orientation struct {
	Swap         bool
	SignX, SignY int
}

// Apply maps a grid offset to a plane offset.
func (o Orientation) Apply(dRow, dCol int) (int, int) {
	if o.Swap {
		return o.SignX * dCol, o.SignY * dRow
	}
	return o.SignX * dRow, o.SignY * dCol
}

var orientations = func() []Orientation {
	var all []Orientation
	for _, swap := range []bool{false, true} {
		for _, sx := range []int{1, -1} {
			for _, sy := range []int{1, -1} {
				all = append(all, Orientation{swap, sx, sy})
			}
		}
	}
	return all
}()

// Place tries the eight orientations; for each, the spacing between neighbouring lights is fixed by the first
// anchor pair and must reproduce every anchor exactly. It returns where light id ends up.
func Place(in Input, anchors []Anchor, id int) (x, y int) {
	g := Untangle(in)
	type cell struct{ row, col int }
	where := make([]cell, len(in.Adjacent))
	for i, light := range g.Cells {
		where[light] = cell{i / g.Size, i % g.Size}
	}
	origin := anchors[0]
	o0 := where[origin.ID]
	offset := func(o Orientation, light int) (int, int) {
		return o.Apply(where[light].row-o0.row, where[light].col-o0.col)
	}
	for _, o := range orientations {
		ux, uy := offset(o, anchors[1].ID)
		dx, dy := anchors[1].X-origin.X, anchors[1].Y-origin.Y
		var spacing int // plane units per wire
		if ux != 0 {
			spacing = dx / ux
		} else {
			spacing = dy / uy
		}
		if spacing <= 0 {
			continue
		}
		fits := true
		for _, a := range anchors {
			px, py := offset(o, a.ID)
			if origin.X+spacing*px != a.X || origin.Y+spacing*py != a.Y {
				fits = false
				break
			}
		}
		if fits {
			tx, ty := offset(o, id)
			return origin.X + spacing*tx, origin.Y + spacing*ty
		}
	}
	panic("no orientation matches the anchors")
}

// Part2 returns the "x,y" coordinates of light 2026 once the square is placed on the anchors.
func Part2(in Input) string {
	x, y := Place(in, Anchors, TargetID)
	return strconv.Itoa(x) + "," + strconv.Itoa(y)
}
