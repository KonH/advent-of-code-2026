package main

// Day 12: Unfathomable Workshop (optimized set).
//
// Same model as the baseline: every room type gets a symmetric 4x4 door-to-door distance matrix per level (level 0
// by BFS in the mundane diagram, level k from the level k-1 matrices over the n x n grid of sub-blocks). Level k is
// computed differently:
//
//  1. Structure once, weights per level. Which door pairs of a sub-block are connected (a 6-bit pattern per room)
//     does not depend on the distances, so each room's graph is built once per pattern: one node per doorway
//     between neighbouring sub-blocks ("door point") plus the block's four doors, an edge per connected door pair of
//     a sub-block (weight = matrix entry + 1 for the step through the next doorway; one too many per path,
//     subtracted at the end). Outer doorways other than the middle ones are dropped (triangle inequality), dead ends
//     are peeled off, chains of degree-2 door points become single edges whose weight is a sum of matrix entries.
//  2. Shortest-path trees are reused: Dijkstra runs only when there is no tree yet or the old tree fails its
//     certificate (distances recomputed along the tree with the new weights, every non-tree edge checked both ways).
//  3. Symmetry: only sources Top, Bottom, Left run, only for connected pairs; the top level needs only root
//     Left -> Right; rooms not used below the root are skipped.

import (
	"bytes"
	"container/heap"
	"math/bits"
)

const (
	inf        = int64(1) << 62
	expansions = 8
)

var pairIdx = [4][4]int{{-1, 0, 1, 2}, {0, -1, 3, 4}, {1, 3, -1, 5}, {2, 4, 5, -1}}
var di = [4]int{-1, 1, 0, 0}
var dj = [4]int{0, 0, -1, 1}
var facing = [4]int{1, 0, 3, 2}

// Input holds all room types in flat arrays: room r's grid of room indices is Names[r*n*n:], its mundane diagram
// Open[r*n*n:] (1 = floor); Root = index of room 'T' (-1 if missing).
type Input struct {
	Rooms, N, Root int
	Names, Open    []uint8
}

// Answer is the type returned by Part1 and Part2; fold feeds it into the benchmark's anti-optimisation sink.
type Answer = int64

func fold(a Answer) int64 { return a }

func isSpace(c byte) bool { return c == ' ' || c == '\r' || c == '\t' }

// Parse reads the "Room "X":" blocks (n lines of names, then n lines of walls) straight from the bytes.
func Parse(data []byte) Input {
	type roomLines struct {
		name  byte
		lines [][]byte
	}
	rooms := make([]roomLines, 0, 64)
	for p := 0; p < len(data); {
		e := bytes.IndexByte(data[p:], '\n')
		if e < 0 {
			e = len(data)
		} else {
			e += p
		}
		a, b := p, e
		for a < b && isSpace(data[a]) {
			a++
		}
		for b > a && isSpace(data[b-1]) {
			b--
		}
		line := data[a:b]
		if len(line) >= 7 && bytes.HasPrefix(line, []byte(`Room "`)) {
			rooms = append(rooms, roomLines{line[6], make([][]byte, 0, 64)})
		} else if len(line) > 0 && len(rooms) > 0 {
			rooms[len(rooms)-1].lines = append(rooms[len(rooms)-1].lines, line)
		}
		p = e + 1
	}
	in := Input{Rooms: len(rooms), Root: -1}
	if len(rooms) == 0 {
		return in
	}
	n := len(rooms[0].lines) / 2
	nn := n * n
	in.N = n
	var index [256]uint8 // room index + 1, 0 = unknown name
	for r, room := range rooms {
		index[room.name] = uint8(r + 1)
	}
	in.Root = int(index['T']) - 1
	in.Names = make([]uint8, len(rooms)*nn)
	in.Open = make([]uint8, len(rooms)*nn)
	var floor [256]uint8
	floor['.'] = 1
	bad := false
	for r, room := range rooms {
		if len(room.lines) != 2*n {
			panic("rooms of different sizes")
		}
		for i := 0; i < n; i++ {
			nl, wl := room.lines[i], room.lines[n+i]
			if len(nl) != n || len(wl) != n {
				panic("non-square room")
			}
			names := in.Names[r*nn+i*n : r*nn+i*n+n]
			open := in.Open[r*nn+i*n : r*nn+i*n+n]
			for j, ch := range nl {
				q := index[ch]
				bad = bad || q == 0
				names[j] = q - 1
			}
			for j, ch := range wl {
				open[j] = floor[ch]
			}
		}
	}
	if bad {
		panic("unknown room name")
	}
	return in
}

type tree struct {
	valid            bool
	ordV, ordP, ordE []int32 // nodes in Dijkstra order (without the source), parent, parent edge
	nonTree          []int32
}

type graph struct {
	built          bool
	pat            []uint8
	junctions      int
	term, comp     [4]int
	outPattern     uint8
	eu, ev, toff   []int32
	terms          []int16
	pre, w         []int64
	aoff, anb, aed []int32
	tree           [3]tree
}

type solver struct {
	in            *Input
	n, nn, d      int
	termDp        [4]int
	distinct      [][]uint8
	graphs        []graph
	nb            []int32
	nt            []int16
	cnt, isTerm   []uint8
	dpOf          []int32
	deg           []int8
	dead          []uint8
	jid, stack    []int32
	jnode, compOf []int32
	dist          []int64
	par, ped      []int32
	isTree        []uint8
	pheap         []uint64
}

func newSolver(in *Input) *solver {
	n, nn := in.N, in.N*in.N
	s := &solver{in: in, n: n, nn: nn}
	s.distinct = make([][]uint8, in.Rooms)
	seen := make([]bool, in.Rooms)
	for r := range s.distinct {
		clear(seen)
		for _, q := range in.Names[r*nn : (r+1)*nn] {
			if !seen[q] {
				seen[q] = true
				s.distinct[r] = append(s.distinct[r], q)
			}
		}
	}
	s.graphs = make([]graph, in.Rooms)
	h, m := n*(n-1), n/2
	s.d = 2*h + 4
	for t := range 4 {
		s.termDp[t] = 2*h + t
	}
	s.dpOf = make([]int32, 4*nn)
	term := func(k int, cond bool) int32 {
		if cond {
			return int32(s.termDp[k])
		}
		return -1
	}
	for i := 0; i < n; i++ {
		for j := 0; j < n; j++ {
			c := i*n + j
			if i > 0 {
				s.dpOf[c*4] = int32(h + (i-1)*n + j)
			} else {
				s.dpOf[c*4] = term(0, j == m)
			}
			if i < n-1 {
				s.dpOf[c*4+1] = int32(h + i*n + j)
			} else {
				s.dpOf[c*4+1] = term(1, j == m)
			}
			if j > 0 {
				s.dpOf[c*4+2] = int32(i*(n-1) + j - 1)
			} else {
				s.dpOf[c*4+2] = term(2, i == m)
			}
			if j < n-1 {
				s.dpOf[c*4+3] = int32(i*(n-1) + j)
			} else {
				s.dpOf[c*4+3] = term(3, i == m)
			}
		}
	}
	d := s.d
	s.nb, s.nt = make([]int32, 6*d), make([]int16, 6*d)
	s.cnt, s.isTerm = make([]uint8, d), make([]uint8, d)
	for _, t := range s.termDp {
		s.isTerm[t] = 1
	}
	s.deg, s.dead, s.jid = make([]int8, d), make([]uint8, d), make([]int32, d)
	s.stack, s.jnode, s.compOf = make([]int32, 0, d), make([]int32, 0, d), make([]int32, 0, d)
	return s
}

// mundane: level 0 by BFS in the mundane diagram from doors Top, Bottom, Left (targets > source), early exit.
func (s *solver) mundane(r int, w []int64) uint8 {
	n, nn := s.n, s.nn
	st, m := n+2, n/2
	open := make([]uint8, st*st)
	o := s.in.Open[r*nn : (r+1)*nn]
	for i := 0; i < n; i++ {
		copy(open[(i+1)*st+1:(i+1)*st+1+n], o[i*n:(i+1)*n])
	}
	door := [4]int{st + m + 1, n*st + m + 1, (m+1)*st + 1, (m+1)*st + n}
	d := make([]int32, st*st)
	q := make([]int32, st*st)
	var pattern uint8
	for p := range 6 {
		w[p] = inf
	}
	off := [4]int{-st, st, -1, 1}
	for a := 0; a < 3; a++ {
		for i := range d {
			d[i] = -1
		}
		left := 3 - a
		d[door[a]] = 0
		qh, qt := 0, 1
		q[0] = int32(door[a])
		for qh < qt && left > 0 {
			v := int(q[qh])
			qh++
			for b := a + 1; b < 4; b++ {
				if p := pairIdx[a][b]; door[b] == v && w[p] == inf {
					w[p] = int64(d[v])
					pattern |= 1 << p
					left--
				}
			}
			for _, k := range off {
				u := v + k
				if open[u] != 0 && d[u] < 0 {
					d[u] = d[v] + 1
					q[qt] = int32(u)
					qt++
				}
			}
		}
	}
	return pattern
}

func (s *solver) build(r int, pat []uint8) {
	nn, d := s.nn, s.d
	names := s.in.Names[r*nn : (r+1)*nn]
	nb, nt, cnt := s.nb, s.nt, s.cnt
	clear(cnt)
	for c := 0; c < nn; c++ {
		bitsP := int(pat[names[c]])
		if bitsP == 0 {
			continue
		}
		base := int(names[c]) * 6
		dp := s.dpOf[c*4 : c*4+4]
		for a := 0; a < 4; a++ {
			for b := a + 1; b < 4; b++ {
				p := pairIdx[a][b]
				x, y := dp[a], dp[b]
				if bitsP>>p&1 != 0 && x >= 0 && y >= 0 {
					term := int16(base + p)
					nb[6*int(x)+int(cnt[x])], nt[6*int(x)+int(cnt[x])] = y, term
					cnt[x]++
					nb[6*int(y)+int(cnt[y])], nt[6*int(y)+int(cnt[y])] = x, term
					cnt[y]++
				}
			}
		}
	}
	// peel dead ends (degree <= 1, not a door of the block)
	deg, dead, jid, isTerm := s.deg, s.dead, s.jid, s.isTerm
	stack := s.stack[:0]
	for v := 0; v < d; v++ {
		deg[v], dead[v], jid[v] = int8(cnt[v]), 0, -1
		if cnt[v] <= 1 && isTerm[v] == 0 {
			stack = append(stack, int32(v))
		}
	}
	for len(stack) > 0 {
		v := int(stack[len(stack)-1])
		stack = stack[:len(stack)-1]
		if dead[v] != 0 {
			continue
		}
		dead[v] = 1
		for k := 0; k < int(cnt[v]); k++ {
			u := nb[6*v+k]
			if dead[u] == 0 {
				deg[u]--
				if deg[u] <= 1 && isTerm[u] == 0 {
					stack = append(stack, u)
				}
			}
		}
	}
	s.stack = stack
	// walk the chains outward from the doors: junctions get ids in order of discovery, every chain becomes one
	// edge, components are labelled by the first door that reaches them; chain interiors are marked (-2) so each
	// chain is walked once, a direct junction-junction edge is recorded from its lower-id end
	g := &s.graphs[r]
	if cap(g.terms) == 0 {
		g.toff, g.terms = make([]int32, 0, 2*d), make([]int16, 0, 3*d)
		g.eu, g.ev = make([]int32, 0, 2*d), make([]int32, 0, 2*d)
	}
	g.toff, g.terms, g.eu, g.ev = append(g.toff[:0], 0), g.terms[:0], g.eu[:0], g.ev[:0]
	jnode, compOf := s.jnode[:0], s.compOf[:0]
	for t := 0; t < 4; t++ {
		td := s.termDp[t]
		if jid[td] >= 0 {
			continue
		}
		jid[td] = int32(len(jnode))
		jnode, compOf = append(jnode, int32(td)), append(compOf, int32(t))
		for qi := len(jnode) - 1; qi < len(jnode); qi++ {
			un, ju := int(jnode[qi]), int32(qi)
			for k0 := 0; k0 < int(cnt[un]); k0++ {
				cur := int(nb[6*un+k0])
				if dead[cur] != 0 || jid[cur] == -2 {
					continue
				}
				mark := len(g.terms)
				g.terms = append(g.terms, nt[6*un+k0])
				prev, interior := un, false
				for jid[cur] == -1 && deg[cur] == 2 && isTerm[cur] == 0 {
					jid[cur], interior = -2, true
					k := 0
					for {
						x := int(nb[6*cur+k])
						if dead[x] == 0 && x != prev {
							break
						}
						k++
					}
					g.terms = append(g.terms, nt[6*cur+k])
					prev, cur = cur, int(nb[6*cur+k])
				}
				if jid[cur] < 0 {
					jid[cur] = int32(len(jnode))
					jnode, compOf = append(jnode, int32(cur)), append(compOf, int32(t))
				}
				if jw := jid[cur]; jw != ju && (interior || ju < jw) {
					g.eu, g.ev = append(g.eu, ju), append(g.ev, jw)
					g.toff = append(g.toff, int32(len(g.terms)))
				} else {
					g.terms = g.terms[:mark]
				}
			}
		}
	}
	s.jnode, s.compOf = jnode, compOf
	g.junctions = len(jnode)
	for t := 0; t < 4; t++ {
		g.term[t] = int(jid[s.termDp[t]])
		g.comp[t] = int(compOf[g.term[t]])
	}
	g.outPattern = 0
	for a := 0; a < 4; a++ {
		for b := a + 1; b < 4; b++ {
			if g.comp[a] == g.comp[b] {
				g.outPattern |= 1 << pairIdx[a][b]
			}
		}
	}
	e, j := len(g.eu), g.junctions
	g.aoff = make([]int32, j+1)
	for i := 0; i < e; i++ {
		g.aoff[g.eu[i]+1]++
		g.aoff[g.ev[i]+1]++
	}
	for v := 0; v < j; v++ {
		g.aoff[v+1] += g.aoff[v]
	}
	g.anb, g.aed = make([]int32, 2*e), make([]int32, 2*e)
	fill := make([]int32, j)
	copy(fill, g.aoff[:j])
	for i := 0; i < e; i++ {
		u, v := g.eu[i], g.ev[i]
		g.anb[fill[u]], g.aed[fill[u]] = v, int32(i)
		fill[u]++
		g.anb[fill[v]], g.aed[fill[v]] = u, int32(i)
		fill[v]++
	}
	g.w = make([]int64, e)
	g.pre = make([]int64, len(g.terms)+1)
	for t := range g.tree {
		g.tree[t].valid = false
	}
	g.pat = g.pat[:0]
	for _, q := range s.distinct[r] {
		g.pat = append(g.pat, pat[q])
	}
	g.built = true
}

type pairHeap []struct {
	d int64
	v int32
}

func (h pairHeap) Len() int           { return len(h) }
func (h pairHeap) Less(a, b int) bool { return h[a].d < h[b].d }
func (h pairHeap) Swap(a, b int)      { h[a], h[b] = h[b], h[a] }
func (h *pairHeap) Push(x any) {
	*h = append(*h, x.(struct {
		d int64
		v int32
	}))
}
func (h *pairHeap) Pop() any {
	old := *h
	it := old[len(old)-1]
	*h = old[:len(old)-1]
	return it
}

// dijkstra over the contracted graph, recording the shortest-path tree. Heap entries are packed into one uint64
// (distance << bits | node) when the total edge weight allows it, else (distance, node) pairs.
func (s *solver) dijkstra(g *graph, src int, t *tree, totalWeight int64) {
	j, e := g.junctions, len(g.eu)
	if cap(s.dist) < j {
		s.dist, s.par, s.ped = make([]int64, j), make([]int32, j), make([]int32, j)
	}
	dist, par, ped := s.dist[:j], s.par[:j], s.ped[:j]
	for i := range dist {
		dist[i] = inf
	}
	if cap(t.ordV) < j {
		t.ordV, t.ordP, t.ordE, t.nonTree = make([]int32, 0, j), make([]int32, 0, j), make([]int32, 0, j), make([]int32, 0, e)
	}
	ordV, ordP, ordE := t.ordV[:0], t.ordP[:0], t.ordE[:0]
	srcNode := g.term[src]
	dist[srcNode] = 0
	aoff, anb, aed, w := g.aoff, g.anb, g.aed, g.w
	nbits := uint(bits.Len(uint(j)))
	if totalWeight < int64(1)<<(62-nbits) {
		h := s.pheap[:0]
		mask := uint64(1)<<nbits - 1
		push := func(d int64, v int) {
			key := uint64(d)<<nbits | uint64(v)
			i := len(h)
			h = append(h, key)
			for i > 0 {
				p := (i - 1) >> 1
				if h[p] <= key {
					break
				}
				h[i] = h[p]
				i = p
			}
			h[i] = key
		}
		push(0, srcNode)
		for len(h) > 0 {
			top := h[0]
			last := h[len(h)-1]
			h = h[:len(h)-1]
			size := len(h)
			if size > 0 {
				i := 0
				for {
					c := 2*i + 1
					if c >= size {
						break
					}
					if c+1 < size && h[c+1] < h[c] {
						c++
					}
					if h[c] >= last {
						break
					}
					h[i] = h[c]
					i = c
				}
				h[i] = last
			}
			v := int(top & mask)
			d := int64(top >> nbits)
			if d != dist[v] {
				continue
			}
			if v != srcNode {
				ordV, ordP, ordE = append(ordV, int32(v)), append(ordP, par[v]), append(ordE, ped[v])
			}
			for k := aoff[v]; k < aoff[v+1]; k++ {
				u, ed := anb[k], aed[k]
				if nd := d + w[ed]; nd < dist[u] {
					dist[u], par[u], ped[u] = nd, int32(v), ed
					push(nd, int(u))
				}
			}
		}
		s.pheap = h
	} else {
		h := &pairHeap{}
		heap.Push(h, struct {
			d int64
			v int32
		}{0, int32(srcNode)})
		for h.Len() > 0 {
			it := heap.Pop(h).(struct {
				d int64
				v int32
			})
			v, d := int(it.v), it.d
			if d != dist[v] {
				continue
			}
			if v != srcNode {
				ordV, ordP, ordE = append(ordV, int32(v)), append(ordP, par[v]), append(ordE, ped[v])
			}
			for k := aoff[v]; k < aoff[v+1]; k++ {
				u, ed := anb[k], aed[k]
				if nd := d + w[ed]; nd < dist[u] {
					dist[u], par[u], ped[u] = nd, int32(v), ed
					heap.Push(h, struct {
						d int64
						v int32
					}{nd, u})
				}
			}
		}
	}
	if cap(s.isTree) < e {
		s.isTree = make([]uint8, e)
	}
	isTree := s.isTree[:e]
	clear(isTree)
	for _, ed := range ordE {
		isTree[ed] = 1
	}
	nonTree := t.nonTree[:0]
	for i := 0; i < e; i++ {
		if isTree[i] == 0 && dist[g.eu[i]] < inf {
			nonTree = append(nonTree, int32(i))
		}
	}
	t.ordV, t.ordP, t.ordE, t.nonTree, t.valid = ordV, ordP, ordE, nonTree, true
}

// evalTree recomputes the distances from door src along the stored tree; false if the certificate fails.
func (s *solver) evalTree(g *graph, src int, t *tree) bool {
	d, w := s.dist, g.w
	d[g.term[src]] = 0
	ordP, ordE := t.ordP, t.ordE[:len(t.ordP)]
	for i, v := range t.ordV[:len(ordP)] {
		d[v] = d[ordP[i]] + w[ordE[i]]
	}
	ok := true
	eu, ev := g.eu, g.ev
	for _, e := range t.nonTree {
		a, b, x := d[eu[e]], d[ev[e]], w[e]
		ok = ok && a+x >= b && b+x >= a
	}
	return ok
}

func (s *solver) expand(r int, w1 []int64, pprev []uint8, out []int64, srcMask int) uint8 {
	g := &s.graphs[r]
	same := g.built
	if same {
		for i, q := range s.distinct[r] {
			if g.pat[i] != pprev[q] {
				same = false
				break
			}
		}
	}
	if !same {
		s.build(r, pprev)
	}
	// edge weights: gather (matrix entry + 1) of every hop, prefix-sum, difference per chain
	pre := g.pre[:len(g.terms)+1]
	acc := int64(0)
	pre[0] = 0
	for k, tm := range g.terms {
		acc += w1[tm]
		pre[k+1] = acc
	}
	toff := g.toff
	for e := range g.w {
		g.w[e] = pre[toff[e+1]] - pre[toff[e]]
	}
	if cap(s.dist) < g.junctions {
		s.dist, s.par, s.ped = make([]int64, g.junctions), make([]int32, g.junctions), make([]int32, g.junctions)
	}
	s.dist = s.dist[:cap(s.dist)]
	for p := range 6 {
		out[p] = inf
	}
	for src := 0; src < 3; src++ {
		if srcMask>>src&1 == 0 {
			continue
		}
		any := false
		for t := src + 1; t < 4; t++ {
			any = any || g.comp[t] == g.comp[src]
		}
		if !any {
			continue
		}
		tr := &g.tree[src]
		if !tr.valid || !s.evalTree(g, src, tr) {
			s.dijkstra(g, src, tr, acc)
			s.dist = s.dist[:cap(s.dist)]
		}
		for t := src + 1; t < 4; t++ {
			if g.comp[t] == g.comp[src] {
				out[pairIdx[src][t]] = s.dist[g.term[t]] - 1
			}
		}
	}
	return g.outPattern
}

func (s *solver) run(exp int) int64 {
	rc, root := s.in.Rooms, s.in.Root
	levels := exp + 1
	need := make([][]bool, levels+1)
	for k := range need {
		need[k] = make([]bool, rc)
	}
	need[levels][root] = true
	for k := levels; k > 0; k-- {
		for r := 0; r < rc; r++ {
			if need[k][r] {
				for _, q := range s.distinct[r] {
					need[k-1][q] = true
				}
			}
		}
	}
	wa, wb, w1 := make([]int64, 6*rc), make([]int64, 6*rc), make([]int64, 6*rc)
	pa, pb := make([]uint8, rc), make([]uint8, rc)
	for i := range wa {
		wa[i], wb[i] = inf, inf
	}
	for r := 0; r < rc; r++ {
		if need[0][r] {
			pa[r] = s.mundane(r, wa[6*r:6*r+6])
		}
	}
	for k := 1; k <= levels; k++ {
		mask := 0b111
		if k == levels {
			mask = 0b100 // top level: only Left -> Right
		}
		for i := range wa {
			w1[i] = wa[i] + 1
		}
		for r := 0; r < rc; r++ {
			if need[k][r] {
				pb[r] = s.expand(r, w1, pa, wb[6*r:6*r+6], mask)
			}
		}
		wa, wb = wb, wa
		pa, pb = pb, pa
	}
	if d := wa[6*root+5]; d < inf {
		return d
	}
	return -1
}

// SolveReference is the baseline algorithm (Dijkstra over all 4n^2 (sub-block, side) nodes): reference for the
// tests and the fallback for inputs with a walled-up doorway.
func SolveReference(in Input, exp int) int64 {
	if in.Root < 0 {
		return -1
	}
	n, rc := in.N, in.Rooms
	nn, m := n*n, n/2
	doors := [4]int{m, (n-1)*n + m, m * n, m*n + n - 1}
	dist := make([][4][4]int64, rc)
	for r := 0; r < rc; r++ {
		o := in.Open[r*nn : (r+1)*nn]
		for a := 0; a < 4; a++ {
			d := make([]int64, nn)
			for i := range d {
				d[i] = inf
			}
			d[doors[a]] = 0
			q := []int{doors[a]}
			for len(q) > 0 {
				v := q[0]
				q = q[1:]
				for k := 0; k < 4; k++ {
					i, j := v/n+di[k], v%n+dj[k]
					if i >= 0 && i < n && j >= 0 && j < n && o[i*n+j] != 0 && d[i*n+j] == inf {
						d[i*n+j] = d[v] + 1
						q = append(q, i*n+j)
					}
				}
			}
			for b := 0; b < 4; b++ {
				dist[r][a][b] = d[doors[b]]
			}
		}
	}
	entry := [4]int{m * 4, ((n-1)*n+m)*4 + 1, (m*n)*4 + 2, (m*n+n-1)*4 + 3}
	for level := 0; level <= exp; level++ {
		next := make([][4][4]int64, rc)
		for r := 0; r < rc; r++ {
			names := in.Names[r*nn : (r+1)*nn]
			for a := 0; a < 4; a++ {
				best := make([]int64, 4*nn)
				for i := range best {
					best[i] = inf
				}
				h := &pairHeap{}
				best[entry[a]] = 0
				heap.Push(h, struct {
					d int64
					v int32
				}{0, int32(entry[a])})
				for h.Len() > 0 {
					it := heap.Pop(h).(struct {
						d int64
						v int32
					})
					d, v := it.d, int(it.v)
					if d > best[v] {
						continue
					}
					c, side := v/4, v%4
					relax := func(u int, nd int64) {
						if nd < best[u] {
							best[u] = nd
							heap.Push(h, struct {
								d int64
								v int32
							}{nd, int32(u)})
						}
					}
					inner := dist[names[c]][side]
					for o := 0; o < 4; o++ {
						if o != side && inner[o] < inf {
							relax(c*4+o, d+inner[o])
						}
					}
					if i, j := c/n+di[side], c%n+dj[side]; i >= 0 && i < n && j >= 0 && j < n {
						relax((i*n+j)*4+facing[side], d+1)
					}
				}
				for b := 0; b < 4; b++ {
					next[r][a][b] = best[entry[b]]
				}
			}
		}
		dist = next
	}
	if d := dist[in.Root][2][3]; d < inf {
		return d
	}
	return -1
}

// Solve returns the fewest steps across the map after the given number of recursive expansions (-1 if none).
func Solve(in Input, exp int) int64 {
	if in.Root < 0 || in.N == 0 {
		return -1
	}
	n, nn := in.N, in.N*in.N
	m := n / 2
	doors := [4]int{m, (n-1)*n + m, m * n, m*n + n - 1}
	for r := 0; r < in.Rooms; r++ {
		for _, d := range doors {
			if in.Open[r*nn+d] == 0 {
				return SolveReference(in, exp)
			}
		}
	}
	return newSolver(&in).run(exp)
}

// Part1 solves part 1.
func Part1(in Input) Answer { return Solve(in, expansions) }

// Part2: day 12 has no second puzzle (the last star is awarded for all the others).
func Part2(in Input) Answer { return 0 }
