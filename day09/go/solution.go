// Day 9: Peaceful Parlor. Every trace connects in exactly two of the four directions and connections are mutual, so
// each side of each trace tile has an edge state: connected, not connected or unknown. Local rules (mirroring across
// shared edges, and the degree rule "exactly two connections") are propagated with a work queue until stable; tiles
// whose four sides are decided then have a known shape.
package main

import (
	"math/bits"
	"strings"
)

const all = 0b1111

// Board is the grid with a one-tile border of obstructions, stored flat (row-major, stride = width + 2).
// known holds the port mask of tiles given in the input (bit 0 = N, 1 = E, 2 = S, 3 = W), 0 for '.'.
type Board struct {
	height, width, stride int
	obst, known           []uint8
}

// Input is the parsed puzzle input.
type Input = *Board

func portMask(ch byte) uint8 {
	switch ch {
	case '|':
		return 0b0101
	case '-':
		return 0b1010
	case 'F':
		return 0b0110
	case '7':
		return 0b1100
	case 'L':
		return 0b0011
	case 'J':
		return 0b1001
	}
	return 0
}

// cost is the base print time of the shape with this port mask (0 if the mask is not a shape).
func cost(mask uint8) int64 {
	switch mask {
	case 0b0101:
		return 2 // |
	case 0b1010:
		return 3 // -
	case 0b0110:
		return 5 // F
	case 0b1100:
		return 7 // 7
	case 0b0011:
		return 11 // L
	case 0b1001:
		return 13 // J
	}
	return 0
}

// Parse splits the input into rows and builds the padded board.
func Parse(text string) Input {
	var rows []string
	for _, line := range strings.Split(text, "\n") {
		line = strings.TrimSpace(line)
		if line != "" {
			rows = append(rows, line)
		}
	}
	b := &Board{height: len(rows), width: len(rows[0])}
	b.stride = b.width + 2
	n := b.stride * (b.height + 2)
	b.obst = make([]uint8, n)
	b.known = make([]uint8, n)
	for i := range b.obst {
		b.obst[i] = 1
	}
	for r, row := range rows {
		for c := 0; c < len(row); c++ {
			if row[c] == '#' {
				continue
			}
			i := (r+1)*b.stride + c + 1
			b.obst[i] = 0
			b.known[i] = portMask(row[c])
		}
	}
	return b
}

// Deduce propagates the edge states; returns (yes, no) masks per padded cell.
func Deduce(b *Board) (yes, no []uint8) {
	stride, obst := b.stride, b.obst
	n := len(obst)
	yes, no = make([]uint8, n), make([]uint8, n)
	dirs := [4]int{-stride, 1, stride, -1}
	opp := [4]uint8{4, 8, 1, 2}
	var queue []int
	queued := make([]bool, n)
	for i := 0; i < n; i++ {
		if obst[i] != 0 {
			continue
		}
		k := b.known[i]
		var blocked uint8
		for d := 0; d < 4; d++ {
			if obst[i+dirs[d]] != 0 {
				blocked |= 1 << d
			}
		}
		yes[i] = k
		if k != 0 {
			no[i] = blocked | (all ^ k)
		} else {
			no[i] = blocked
		}
		queue = append(queue, i)
		queued[i] = true
	}
	for head := 0; head < len(queue); head++ {
		i := queue[head]
		queued[i] = false
		y, m := yes[i], no[i]
		for d := 0; d < 4; d++ {
			j := i + dirs[d]
			if obst[j] != 0 {
				continue
			}
			bit, obit := uint8(1)<<d, opp[d]
			changed := false
			if y&bit != 0 && yes[j]&obit == 0 {
				yes[j] |= obit
				changed = true
			}
			if m&bit != 0 && no[j]&obit == 0 {
				no[j] |= obit
				changed = true
			}
			if changed && !queued[j] {
				queued[j] = true
				queue = append(queue, j)
			}
		}
		poss := all &^ m
		if y != poss && bits.OnesCount8(poss) == 2 { // only two sides still possible: both connected
			y = poss
		}
		if m != all^y && bits.OnesCount8(y) == 2 { // two connections known: the other sides are not
			m = all ^ y
		}
		if y != yes[i] || m != no[i] {
			yes[i], no[i] = y, m
			if !queued[i] {
				queued[i] = true
				queue = append(queue, i)
			}
		}
	}
	return yes, no
}

// Part1 sums base cost × (1 + row + 1000 × col) over all tiles with a known shape.
func Part1(b Input) int64 {
	yes, no := Deduce(b)
	var total int64
	for r := 0; r < b.height; r++ {
		base := (r+1)*b.stride + 1
		for c := 0; c < b.width; c++ {
			i := base + c
			if b.obst[i] != 0 {
				continue
			}
			if (yes[i] | no[i]) == all {
				total += cost(yes[i]) * int64(1+r+1000*c)
			}
		}
	}
	return total
}


// ---------- Part 2: one single closed loop ----------
// Depth-first search over the edges left undecided by the local rules (fixed order, "connected" tried first).
// A union-find with undo rejects every connected edge that closes a cycle unless the cycle contains every trace tile.

type cell struct{ row, col, index int }
type change struct {
	cell    int
	yes, no uint8
}
type merge struct{ child, parentSize int } // child < 0: redundant union (a cycle through all traces)

type loopSearch struct {
	b               *Board
	dirs            [4]int
	yes, no, queued []uint8
	queue           []int
	head            int
	trail           []change
	ufTrail         []merge
	parent, size    []int
	cells           []cell
}

var opp = [4]int{2, 3, 0, 1}

func newLoopSearch(b *Board) *loopSearch {
	n := len(b.obst)
	s := &loopSearch{b: b, dirs: [4]int{-b.stride, 1, b.stride, -1}}
	s.yes, s.no, s.queued = make([]uint8, n), make([]uint8, n), make([]uint8, n)
	s.parent, s.size = make([]int, n), make([]int, n)
	for i := 0; i < n; i++ {
		s.parent[i] = i
		s.size[i] = 1
	}
	for r := 0; r < b.height; r++ {
		base := (r+1)*b.stride + 1
		for c := 0; c < b.width; c++ {
			if b.obst[base+c] == 0 {
				s.cells = append(s.cells, cell{r, c, base + c})
			}
		}
	}
	return s
}

func pop4(x uint8) int { return bits.OnesCount8(x & 0b1111) }

func (s *loopSearch) push(i int) {
	if s.b.obst[i] == 0 && s.queued[i] == 0 {
		s.queued[i] = 1
		s.queue = append(s.queue, i)
	}
}

func (s *loopSearch) find(a int) int {
	for s.parent[a] != a {
		a = s.parent[a]
	}
	return a
}

func (s *loopSearch) union(a, b int) bool {
	a, b = s.find(a), s.find(b)
	if a == b {
		if s.size[a] != len(s.cells) {
			return false // a closed loop that does not contain every trace
		}
		s.ufTrail = append(s.ufTrail, merge{-1, -1})
		return true
	}
	if s.size[a] < s.size[b] {
		a, b = b, a
	}
	s.ufTrail = append(s.ufTrail, merge{b, s.size[a]})
	s.parent[b] = a
	s.size[a] += s.size[b]
	return true
}

// setSide sets side d of cell i and the opposite side of its neighbour to 1 = connected / 2 = not connected.
func (s *loopSearch) setSide(i, d, value int) bool {
	j := i + s.dirs[d]
	od := opp[d]
	newly := (s.yes[i]|s.no[i])&(1<<d) == 0
	cs := [2]int{i, j}
	bs := [2]int{d, od}
	for t := 0; t < 2; t++ {
		cell, bit := cs[t], uint8(1)<<bs[t]
		y, m := s.yes[cell], s.no[cell]
		if (y|m)&bit != 0 {
			have := m
			if value == 1 {
				have = y
			}
			if have&bit != 0 {
				continue
			}
			return false
		}
		s.trail = append(s.trail, change{cell, y, m})
		if value == 1 {
			s.yes[cell] = y | bit
		} else {
			s.no[cell] = m | bit
		}
	}
	if value == 1 && newly && !s.union(i, j) {
		return false
	}
	s.push(i)
	s.push(j)
	return true
}

func (s *loopSearch) propagate() bool {
	for s.head < len(s.queue) {
		i := s.queue[s.head]
		s.head++
		s.queued[i] = 0
		for d := 0; d < 4; d++ {
			j := i + s.dirs[d]
			if s.b.obst[j] != 0 {
				continue
			}
			bit, obit := uint8(1)<<d, uint8(1)<<opp[d]
			if s.yes[i]&bit != 0 && s.yes[j]&obit == 0 && !s.setSide(j, opp[d], 1) {
				return false
			}
			if s.no[i]&bit != 0 && s.no[j]&obit == 0 && !s.setSide(j, opp[d], 2) {
				return false
			}
		}
		y, m := s.yes[i], s.no[i]
		if pop4(y) > 2 || pop4(all&^(y|m))+pop4(y) < 2 {
			return false
		}
		poss := all &^ m
		if y != poss && pop4(poss) == 2 {
			for d := 0; d < 4; d++ {
				if poss&(1<<d) != 0 && y&(1<<d) == 0 && !s.setSide(i, d, 1) {
					return false
				}
			}
			y = s.yes[i]
		}
		if m != all^y && pop4(y) == 2 {
			for d := 0; d < 4; d++ {
				if y&(1<<d) == 0 && m&(1<<d) == 0 && !s.setSide(i, d, 2) {
					return false
				}
			}
		}
	}
	return true
}

type snapshot struct{ trail, uf int }

func (s *loopSearch) snapshot() snapshot { return snapshot{len(s.trail), len(s.ufTrail)} }

func (s *loopSearch) rollback(sn snapshot) {
	for len(s.trail) > sn.trail {
		ch := s.trail[len(s.trail)-1]
		s.trail = s.trail[:len(s.trail)-1]
		s.yes[ch.cell], s.no[ch.cell] = ch.yes, ch.no
	}
	for len(s.ufTrail) > sn.uf {
		mg := s.ufTrail[len(s.ufTrail)-1]
		s.ufTrail = s.ufTrail[:len(s.ufTrail)-1]
		if mg.child >= 0 {
			s.size[s.parent[mg.child]] = mg.parentSize
			s.parent[mg.child] = mg.child
		}
	}
	s.queue = s.queue[:0]
	s.head = 0
	for i := range s.queued {
		s.queued[i] = 0
	}
}

func (s *loopSearch) initial() bool {
	for _, c := range s.cells {
		i := c.index
		k := s.b.known[i]
		for d := 0; d < 4; d++ {
			if s.b.obst[i+s.dirs[d]] != 0 {
				if !s.setSide(i, d, 2) {
					return false
				}
			} else if k != 0 {
				v := 2
				if k&(1<<d) != 0 {
					v = 1
				}
				if !s.setSide(i, d, v) {
					return false
				}
			}
		}
	}
	return s.propagate()
}

func (s *loopSearch) search(edges [][2]int, pos int, total *int64) {
	for pos < len(edges) && (s.yes[edges[pos][0]]|s.no[edges[pos][0]])&(1<<edges[pos][1]) != 0 {
		pos++
	}
	if pos == len(edges) {
		*total += s.printTime()
		return
	}
	i, d := edges[pos][0], edges[pos][1]
	for value := 1; value <= 2; value++ {
		sn := s.snapshot()
		if s.setSide(i, d, value) && s.propagate() {
			s.search(edges, pos+1, total)
		}
		s.rollback(sn)
	}
}

func (s *loopSearch) printTime() int64 {
	var total int64
	for _, c := range s.cells {
		total += cost(s.yes[c.index]) * int64(1+c.row+1000*c.col)
	}
	return total
}

// Part2 solves part 2: the print time of the fully repaired board whose traces form one closed loop.
func Part2(b Input) int64 {
	s := newLoopSearch(b)
	if !s.initial() {
		return 0
	}
	var edges [][2]int
	for _, c := range s.cells {
		for d := 1; d <= 2; d++ {
			if (s.yes[c.index]|s.no[c.index])&(1<<d) == 0 {
				edges = append(edges, [2]int{c.index, d})
			}
		}
	}
	var total int64
	s.search(edges, 0, &total)
	return total
}
