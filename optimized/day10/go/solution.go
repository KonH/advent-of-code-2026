package main

// Day 10 (optimized set): Icy Expanse.
//
// Part 1: every robot sits alone in its own walled-off maze, so the robot -> shelter assignment falls apart into one
// choice per maze: the BFS distance to the nearest shelter of its component (validated; a region where two robots
// share a component uses the general subset DP).
//
// Part 2: A* over the joint state (one tile per robot packed into a uint64 key) with a bucket queue, an
// open-addressing hash table and stronger pair bounds than the baseline: exact pair distances from a layered reverse
// BFS with one uint64 bit set per tile when one maze fits a 64-tile bounding box, otherwise (tree mazes with one
// shelter) the shortest common supersequence of the two robots' remaining paths from a bit-parallel LCS. Only the
// 16 pairs with the largest bound at the start are kept.

import (
	"bytes"
	"math/bits"
	"slices"
)

const (
	none     = 0xFFFF
	maxPairs = 16
)

// Region is one maze region: a flat grid with a one-tile wall border (stride = width + 2).
type Region struct {
	Stride  int
	Open    []byte
	Shelter []byte
	Robots  []int32
}

// Input is the list of regions.
type Input []Region

// Answer is the type returned by Part1 and Part2; fold feeds it into the benchmark's anti-optimisation sink.
type Answer = int64

func fold(a Answer) int64 { return a }

func addRegion(out Input, rows [][]byte) Input {
	if len(rows) == 0 {
		return out
	}
	width := 0
	for _, r := range rows {
		width = max(width, len(r))
	}
	stride := width + 2
	n := stride * (len(rows) + 2)
	reg := Region{Stride: stride, Open: make([]byte, n), Shelter: make([]byte, n)}
	for y, row := range rows {
		base := (y+1)*stride + 1
		open, shelter := reg.Open[base:base+len(row)], reg.Shelter[base:base+len(row)]
		for x, ch := range row {
			open[x] = b2u(ch != '#')
			shelter[x] = b2u(ch == 'S')
		}
		for x := bytes.IndexByte(row, '@'); x >= 0; {
			reg.Robots = append(reg.Robots, int32(base+x))
			next := bytes.IndexByte(row[x+1:], '@')
			if next < 0 {
				break
			}
			x += next + 1
		}
	}
	return append(out, reg)
}

// Parse splits the bytes into regions.
func Parse(data []byte) Input {
	var out Input
	var rows [][]byte
	for len(data) > 0 {
		i := bytes.IndexByte(data, '\n')
		var line []byte
		if i < 0 {
			line, data = data, nil
		} else {
			line, data = data[:i], data[i+1:]
		}
		for len(line) > 0 && (line[len(line)-1] == '\r' || line[len(line)-1] == ' ') {
			line = line[:len(line)-1]
		}
		if len(line) == 0 {
			out = addRegion(out, rows)
			rows = rows[:0]
		} else {
			rows = append(rows, line)
		}
	}
	return addRegion(out, rows)
}

func b2u(b bool) byte {
	if b {
		return 1
	}
	return 0
}

func deltas(r *Region) [4]int { return [4]int{-r.Stride, r.Stride, -1, 1} }

// RegionCostGeneric: BFS distances of every robot and the minimum assignment over subsets of shelters.
func RegionCostGeneric(r *Region) int64 {
	var shelters []int
	for i, s := range r.Shelter {
		if s != 0 {
			shelters = append(shelters, i)
		}
	}
	delta := deltas(r)
	k, s := len(r.Robots), len(shelters)
	cost := make([][]int64, k)
	dist := make([]int64, len(r.Open))
	for i, robot := range r.Robots {
		for j := range dist {
			dist[j] = -1
		}
		dist[robot] = 0
		q := []int{int(robot)}
		for h := 0; h < len(q); h++ {
			for _, d := range delta {
				if nb := q[h] + d; r.Open[nb] != 0 && dist[nb] < 0 {
					dist[nb] = dist[q[h]] + 1
					q = append(q, nb)
				}
			}
		}
		cost[i] = make([]int64, s)
		for j, sh := range shelters {
			cost[i][j] = dist[sh]
		}
	}
	const inf = int64(1) << 62
	best := make([]int64, 1<<s)
	for i := range best {
		best[i] = inf
	}
	best[0] = 0
	result := inf
	for m := range best {
		if best[m] == inf {
			continue
		}
		i := bits.OnesCount(uint(m))
		if i == k {
			result = min(result, best[m])
			continue
		}
		for j := range s {
			if m>>j&1 == 0 && cost[i][j] >= 0 {
				best[m|1<<j] = min(best[m|1<<j], best[m]+cost[i][j])
			}
		}
	}
	return result
}

// RegionCost: one full branch-free BFS per robot (walls pre-marked as seen); a robot that is already seen shares
// its component with an earlier robot and sends the region to the general path.
func RegionCost(r *Region) int64 {
	delta := deltas(r)
	seen := make([]byte, len(r.Open))
	for i, o := range r.Open {
		seen[i] = o ^ 1
	}
	queue := make([]int32, len(r.Open)+4)
	total := int64(0)
	for _, robot := range r.Robots {
		if seen[robot] != 0 {
			return RegionCostGeneric(r)
		}
		seen[robot] = 1
		queue[0] = robot
		head, tail := 0, 1
		nearest := int64(-1)
		for depth := int64(0); head < tail; depth++ {
			end := tail
			for ; head < end; head++ {
				c := int(queue[head])
				if nearest < 0 && r.Shelter[c] != 0 {
					nearest = depth
				}
				for _, d := range delta {
					nb := c + d
					queue[tail] = int32(nb)
					tail += int(seen[nb] ^ 1)
					seen[nb] = 1
				}
			}
		}
		if nearest < 0 {
			return RegionCostGeneric(r)
		}
		total += nearest
	}
	return total
}

// Part1 multiplies the per-region minimum instruction counts.
func Part1(in Input) Answer {
	p := int64(1)
	for i := range in {
		p *= RegionCost(&in[i])
	}
	return p
}

type maze struct {
	n, start int
	scsOk    bool
	mv       []uint16
	d1       []uint16
	boxOk    bool
	bit      []uint8
	cells    uint64
	goals    uint64
	can      [4]uint64
	delta    [4]int
	rev      []uint8
	jlen     []uint16
}

// buildMazes returns the mazes of all robots in BFS order from the shelters (parents first); ok = false if two
// robots share a component.
func buildMazes(r *Region) ([]maze, bool) {
	delta := deltas(r)
	owner := make([]int32, len(r.Open))
	loc := make([]int32, len(r.Open))
	for i := range owner {
		owner[i], loc[i] = -1, -1
	}
	out := make([]maze, 0, len(r.Robots))
	var comp, order []int
	var par []int32
	var pdir []uint8
	for k, robot32 := range r.Robots {
		robot := int(robot32)
		if owner[robot] >= 0 {
			return nil, false
		}
		comp = append(comp[:0], robot)
		owner[robot] = int32(k)
		order = order[:0]
		edges2 := 0
		for h := 0; h < len(comp); h++ {
			c := comp[h]
			if r.Shelter[c] != 0 {
				order = append(order, c)
			}
			for _, d := range delta {
				nb := c + d
				edges2 += int(r.Open[nb])
				if r.Open[nb] != 0 && owner[nb] < 0 {
					owner[nb] = int32(k)
					comp = append(comp, nb)
				}
			}
		}
		if len(order) == 0 {
			panic("a robot cannot reach any shelter")
		}
		n := len(comp)
		if n > 0xFFFF {
			return nil, false
		}
		m := maze{n: n, scsOk: len(order) == 1 && edges2/2+1 == n, d1: make([]uint16, n)}
		par = slices.Grow(par[:0], n)[:n]
		pdir = slices.Grow(pdir[:0], n)[:n]
		for i := range par {
			par[i], pdir[i] = -1, 0
		}
		for i, c := range order {
			loc[c] = int32(i)
		}
		for h := 0; h < len(order); h++ {
			c := order[h]
			for d := range 4 {
				nb := c + delta[d]
				if r.Open[nb] == 0 || loc[nb] >= 0 {
					continue
				}
				y := len(order)
				loc[nb] = int32(y)
				order = append(order, nb)
				m.d1[y] = m.d1[h] + 1
				par[y] = int32(h)
				pdir[y] = uint8(d ^ 1)
			}
		}
		m.start = int(loc[robot])
		m.mv = make([]uint16, 4*n)
		for x := range n {
			for d := range 4 {
				nb := order[x] + delta[d]
				if r.Open[nb] != 0 {
					m.mv[x*4+d] = uint16(loc[nb])
				} else {
					m.mv[x*4+d] = uint16(x)
				}
			}
		}
		if n <= 64 {
			minR, maxR, minC, maxC := 1<<30, -1, 1<<30, -1
			for _, c := range order {
				minR, maxR = min(minR, c/r.Stride), max(maxR, c/r.Stride)
				minC, maxC = min(minC, c%r.Stride), max(maxC, c%r.Stride)
			}
			bw, bh := maxC-minC+1, maxR-minR+1
			if bw*bh <= 64 {
				m.boxOk = true
				m.delta = [4]int{-bw, bw, -1, 1}
				m.bit = make([]uint8, n)
				for x, c := range order {
					b := (c/r.Stride-minR)*bw + c%r.Stride - minC
					m.bit[x] = uint8(b)
					m.cells |= 1 << b
					if m.d1[x] == 0 {
						m.goals |= 1 << b
					}
					for d := range 4 {
						if int(m.mv[x*4+d]) != x {
							m.can[d] |= 1 << b
						}
					}
				}
			}
		}
		if m.scsOk {
			m.rev = make([]uint8, m.d1[m.start])
			onPath := make([]bool, n)
			for c := int32(m.start); c >= 0; c = par[c] {
				onPath[c] = true
				if m.d1[c] > 0 {
					m.rev[m.d1[c]-1] = pdir[c]
				}
			}
			m.jlen = make([]uint16, n)
			for x := range n {
				if onPath[x] {
					m.jlen[x] = m.d1[x]
				} else {
					m.jlen[x] = m.jlen[par[x]]
				}
			}
		}
		for _, c := range order {
			loc[c] = -1
		}
		out = append(out, m)
	}
	return out, true
}

// exactPair: exact pair distances, table[x*64+b.bit[y]], layered reverse BFS with one uint64 of b positions per a tile.
func exactPair(a, b *maze) []uint16 {
	dist := make([]uint16, a.n*64)
	for i := range dist {
		dist[i] = none
	}
	seen := make([]uint64, a.n)
	front := make([]uint64, a.n)
	next := make([]uint64, a.n)
	for x := 0; x < a.n && a.d1[x] == 0; x++ {
		seen[x], front[x] = b.goals, b.goals
	}
	var stay [4]uint64
	for d := range 4 {
		stay[d] = b.cells &^ b.can[d]
	}
	for level := uint16(0); ; level++ {
		for x := range a.n {
			for m := front[x]; m != 0; m &= m - 1 {
				dist[x*64+bits.TrailingZeros64(m)] = level
			}
		}
		clear(next)
		for d := range 4 {
			sh, can, st := b.delta[d], b.can[d], stay[d]
			for px := range a.n {
				m := front[a.mv[px*4+d]]
				var moved uint64
				if sh > 0 {
					moved = m >> uint(sh)
				} else {
					moved = m << uint(-sh)
				}
				next[px] |= moved&can | m&st
			}
		}
		anyNew := false
		for x := range a.n {
			next[x] &^= seen[x]
			seen[x] |= next[x]
			anyNew = anyNew || next[x] != 0
		}
		if !anyNew {
			break
		}
		front, next = next, front
	}
	return dist
}

// pathScs: bit-parallel LCS (Allison-Dix) of b's reversed path string against every prefix of a's.
type pathScs struct {
	words int
	rows  []uint64
	zeros []uint16
}

func newPathScs(a, b *maze) *pathScs {
	words := len(b.rev)/64 + 1
	var match [4][]uint64
	for c := range match {
		match[c] = make([]uint64, words)
	}
	for j, c := range b.rev {
		match[c][j>>6] |= 1 << (j & 63)
	}
	na := len(a.rev)
	p := &pathScs{words: words, rows: make([]uint64, (na+1)*words), zeros: make([]uint16, (na+1)*(words+1))}
	for k := range words {
		p.rows[k] = ^uint64(0)
	}
	for t := 0; t <= na; t++ {
		v := p.rows[t*words : (t+1)*words]
		if t > 0 {
			prev := p.rows[(t-1)*words : t*words]
			mt := match[a.rev[t-1]]
			var carry uint64
			for k := range words {
				u := prev[k] & mt[k]
				var s uint64
				s, carry = bits.Add64(prev[k], u, carry)
				v[k] = s | prev[k]&^u
			}
		}
		z := p.zeros[t*(words+1) : (t+1)*(words+1)]
		for k := range words {
			z[k+1] = z[k] + uint16(bits.OnesCount64(^v[k]))
		}
	}
	return p
}

func (p *pathScs) lcs(t, length int) int {
	k, rem := length>>6, length&63
	r := int(p.zeros[t*(p.words+1)+k])
	if rem != 0 {
		r += bits.OnesCount64(^p.rows[t*p.words+k] & (1<<rem - 1))
	}
	return r
}

type pair struct {
	i, j  int
	exact []uint16
	scs   *pathScs
}

type slot struct{ key, g uint64 }

// stateTable: open addressing, uint64 key -> g (g == none marks an empty slot).
type stateTable struct {
	slots []slot
	mask  int
	shift uint
	size  int
}

func newStateTable(log uint) *stateTable {
	t := &stateTable{slots: make([]slot, 1<<log), mask: 1<<log - 1, shift: 64 - log}
	for i := range t.slots {
		t.slots[i].g = none
	}
	return t
}

func (t *stateTable) find(key uint64) int {
	i := int((key * 0x9E3779B97F4A7C15) >> t.shift)
	for t.slots[i].g != none && t.slots[i].key != key {
		i = (i + 1) & t.mask
	}
	return i
}

func (t *stateTable) grow() {
	old := t.slots
	*t = *newStateTable(64 - t.shift + 2)
	for _, s := range old {
		if s.g != none {
			t.slots[t.find(s.key)] = s
			t.size++
		}
	}
}

type entry struct {
	key uint64
	g   uint32
}

// BroadcastCost is the fewest broadcast instructions after which every robot of the region sits in a shelter.
func BroadcastCost(r *Region, useExact bool) int64 {
	ms, ok := buildMazes(r)
	if !ok {
		return BroadcastCostGeneric(r)
	}
	k := len(ms)
	if k == 0 {
		return 0
	}
	if k > 64 {
		return BroadcastCostGeneric(r)
	}
	var shift [64]uint
	var field [64]uint64
	total := uint(0)
	for i := range ms {
		w := max(1, uint(bits.Len(uint(ms[i].n-1))))
		shift[i], field[i] = total, 1<<w-1
		total += w
	}
	if total > 64 {
		return BroadcastCostGeneric(r)
	}
	var pairs []pair
	for i := range k {
		for j := i + 1; j < k; j++ {
			if useExact && (ms[i].boxOk || ms[j].boxOk) {
				a, b := i, j
				if !ms[j].boxOk || (ms[i].boxOk && ms[i].n > ms[j].n) {
					a, b = j, i
				}
				pairs = append(pairs, pair{i: a, j: b, exact: exactPair(&ms[a], &ms[b])})
			} else if ms[i].scsOk && ms[j].scsOk {
				pairs = append(pairs, pair{i: i, j: j, scs: newPathScs(&ms[i], &ms[j])})
			}
		}
	}
	bound := func(p *pair, x, y int) int {
		a, b := &ms[p.i], &ms[p.j]
		if p.exact != nil {
			v := p.exact[x*64+int(b.bit[y])]
			if v == none {
				return -1
			}
			return int(v)
		}
		la, lb := int(a.jlen[x]), int(b.jlen[y])
		return max(la+lb-p.scs.lcs(la, lb), int(a.d1[x]), int(b.d1[y]))
	}
	if len(pairs) > maxPairs {
		// the strongest pairs at the start prune almost as well as all of them, at a fraction of the cost
		idx := make([]int, len(pairs))
		val := make([]int, len(pairs))
		for q := range pairs {
			idx[q] = q
			val[q] = bound(&pairs[q], ms[pairs[q].i].start, ms[pairs[q].j].start)
		}
		slices.SortStableFunc(idx, func(x, y int) int { return val[y] - val[x] })
		keep := make([]pair, maxPairs)
		for q := range keep {
			keep[q] = pairs[idx[q]]
		}
		pairs = keep
	}
	covered := make([]bool, k)
	for _, p := range pairs {
		covered[p.i], covered[p.j] = true, true
	}
	singles := slices.Contains(covered, false)
	h := func(s *[64]uint16) int {
		best := 0
		if singles {
			for i := range k {
				best = max(best, int(ms[i].d1[s[i]]))
			}
		}
		for q := range pairs {
			v := bound(&pairs[q], int(s[pairs[q].i]), int(s[pairs[q].j]))
			if v < 0 {
				return -1
			}
			best = max(best, v)
		}
		return best
	}
	var pos, next [64]uint16
	for i := range k {
		pos[i] = uint16(ms[i].start)
	}
	h0 := h(&pos)
	if h0 < 0 {
		panic("the robots can never all be in shelters at once")
	}
	var startKey uint64
	for i := range k {
		startKey |= uint64(pos[i]) << shift[i]
	}
	cells := 0
	for i := range ms {
		cells += ms[i].n
	}
	seen := newStateTable(min(16, max(10, uint(bits.Len(uint(cells*64))))))
	seen.slots[seen.find(startKey)] = slot{startKey, 0}
	seen.size = 1
	buckets := make([][]entry, 64)
	buckets[0] = append(buckets[0], entry{startKey, 0})
	for f := 0; f < len(buckets); f++ {
		for len(buckets[f]) > 0 {
			e := buckets[f][len(buckets[f])-1]
			buckets[f] = buckets[f][:len(buckets[f])-1]
			if seen.slots[seen.find(e.key)].g < uint64(e.g) {
				continue
			}
			done := true
			for i := range k {
				pos[i] = uint16((e.key >> shift[i]) & field[i])
				done = done && ms[i].d1[pos[i]] == 0
			}
			if done {
				return int64(e.g)
			}
			g1 := e.g + 1
			for d := range 4 {
				var key uint64
				for i := range k {
					next[i] = ms[i].mv[int(pos[i])*4+d]
					key |= uint64(next[i]) << shift[i]
				}
				s := seen.find(key)
				old := seen.slots[s].g
				if old != none && old <= uint64(g1) {
					continue
				}
				hv := h(&next)
				if hv < 0 {
					continue
				}
				if old == none {
					if 2*(seen.size+1) > seen.mask+1 {
						seen.grow()
						s = seen.find(key)
					}
					seen.size++
				}
				seen.slots[s] = slot{key, uint64(g1)}
				fb := max(f, int(g1)+hv-h0)
				for fb >= len(buckets) {
					buckets = append(buckets, nil)
				}
				buckets[fb] = append(buckets[fb], entry{key, g1})
			}
		}
	}
	panic("the robots can never all be in shelters at once")
}

// BroadcastCostGeneric: general path (more than 64 key bits, or two robots in one maze) with string states and the
// single-robot bound; two robots in one maze are rejected like in the baseline.
func BroadcastCostGeneric(r *Region) int64 {
	ms, ok := buildMazes(r)
	if !ok {
		panic("two robots share one maze")
	}
	k := len(ms)
	h := func(s []uint16) int {
		best := 0
		for i := range k {
			best = max(best, int(ms[i].d1[s[i]]))
		}
		return best
	}
	pack := func(s []uint16) string {
		b := make([]byte, 2*k)
		for i, v := range s {
			b[2*i], b[2*i+1] = byte(v), byte(v>>8)
		}
		return string(b)
	}
	type node struct {
		s []uint16
		g int
	}
	start := make([]uint16, k)
	for i := range k {
		start[i] = uint16(ms[i].start)
	}
	best := map[string]int{pack(start): 0}
	buckets := make([][]node, h(start)+1)
	buckets[h(start)] = append(buckets[h(start)], node{start, 0})
	for f := 0; f < len(buckets); f++ {
		for len(buckets[f]) > 0 {
			nd := buckets[f][len(buckets[f])-1]
			buckets[f] = buckets[f][:len(buckets[f])-1]
			if best[pack(nd.s)] < nd.g {
				continue
			}
			if h(nd.s) == 0 {
				return int64(nd.g)
			}
			for d := range 4 {
				n := make([]uint16, k)
				for i := range k {
					n[i] = ms[i].mv[int(nd.s[i])*4+d]
				}
				key := pack(n)
				if g, seen := best[key]; seen && g <= nd.g+1 {
					continue
				}
				best[key] = nd.g + 1
				fb := nd.g + 1 + h(n)
				for fb >= len(buckets) {
					buckets = append(buckets, nil)
				}
				buckets[fb] = append(buckets[fb], node{n, nd.g + 1})
			}
		}
	}
	panic("the robots can never all be in shelters at once")
}

// Part2 multiplies the per-region minimum broadcast instruction counts.
func Part2(in Input) Answer {
	p := int64(1)
	for i := range in {
		p *= BroadcastCost(&in[i], true)
	}
	return p
}
