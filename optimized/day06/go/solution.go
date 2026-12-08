package main

// Day 6 (optimized set), same design as the C++ variant:
//   - Parse: AVX-512 separator bitmask (simd/archsimd) -> each number converted from the 8 bytes before its
//     separator (SWAR), wires appended branch-free to two uint16 edge arrays; then fixed 4-slot adjacency rows
//     without a duplicate test. A complete n x n grid has exactly 2n(n-1) distinct wires, so a matching wire
//     count (and no degree > 4) proves there were no duplicates; otherwise a slow path dedupes.
//   - Part1: walk the main diagonal from a corner using local structure only (n/2 steps), no BFS.
//   - Part2: rebuild the grid row by row until anchors 1, 2, 3 and the target are placed; try the 8 symmetries.

import (
	"encoding/binary"
	"math/bits"
	"simd/archsimd"
	"strconv"
	"unsafe"
)

const none = 0xFFFF

// Graph: neighbours of light id are Adj[4*id : 4*id+4] (unused = none).
type Graph struct {
	Adj    []uint16
	Deg    []uint16
	Lights int
}

type Input = *Graph

type Anchor struct {
	ID   int
	X, Y int64
}

var anchors = []Anchor{{1, 47, 30}, {2, 29, 59}, {3, 56, 35}}

const targetID = 2026

func fold[T int64 | string](a T) int64 {
	switch v := any(a).(type) {
	case int64:
		return v
	case string:
		return int64(len(v))
	}
	return 0
}

func row64(adj []uint16, id int) uint64 {
	return *(*uint64)(unsafe.Pointer(&adj[4*id]))
}

func rowHas(row uint64, v uint32) bool {
	x := row ^ (0x0001000100010001 * uint64(v))
	return (x-0x0001000100010001)&^x&0x8000800080008000 != 0
}

func number(w uint64, l int) uint32 {
	x := (w & 0x0F0F0F0F0F0F0F0F) & (^uint64(0) << (64 - 8*l))
	x = x*10 + x>>8
	x = ((x & 0x00FF00FF00FF00FF) * (1 + 100<<16)) >> 16
	x = ((x & 0x0000FFFF0000FFFF) * (1 + 10000<<32)) >> 32
	return uint32(x)
}

func isqrt(v int) int {
	n := 0
	for (n+1)*(n+1) <= v {
		n++
	}
	return n
}

func Parse(data []byte) Input {
	n := len(data)
	ea := make([]uint16, n/2+2)
	eb := make([]uint16, n/2+2)
	edges, prev := 0, -1
	var head, maxID uint32
	zero := archsimd.BroadcastUint8x64('0')
	nine := archsimd.BroadcastUint8x64(9)
	var buf [64]byte
	for blk := 0; blk < n; blk += 64 {
		var m uint64
		if blk+64 <= n {
			m = archsimd.LoadUint8x64Array((*[64]byte)(data[blk:])).Sub(zero).Greater(nine).ToBits()
		} else {
			for i := range buf {
				buf[i] = '\n'
			}
			copy(buf[:], data[blk:])
			m = archsimd.LoadUint8x64Array(&buf).Sub(zero).Greater(nine).ToBits() & (1<<(n-blk) - 1)
			if data[n-1]-'0' <= 9 {
				m |= 1 << (n - blk) // virtual separator after a final number
			}
		}
		for ; m != 0; m &= m - 1 {
			sep := blk + bits.TrailingZeros64(m)
			l := sep - prev - 1
			prev = sep
			if l == 0 {
				continue
			}
			if l > 5 {
				panic("light id too large")
			}
			var w uint64
			if sep >= 8 {
				w = binary.LittleEndian.Uint64(data[sep-8:])
			} else {
				for i := 0; i < sep; i++ {
					w |= uint64(data[i]) << (8 * (8 - sep + i))
				}
			}
			v := number(w, l)
			isHead := sep < n && data[sep] == '-'
			maxID = max(maxID, v)
			ea[edges] = uint16(head)
			eb[edges] = uint16(v)
			if !isHead {
				edges++
			} else {
				head = v
			}
		}
	}
	if maxID >= none {
		panic("light id too large")
	}
	cp := int(maxID) + 1
	adj := make([]uint16, cp*4)
	for i := range adj {
		adj[i] = none
	}
	deg := make([]uint16, cp)
	var over uint16
	for i := 0; i < edges; i++ {
		a, b := int(ea[i]), int(eb[i])
		da := deg[a]
		adj[4*a+int(da&3)] = uint16(b)
		deg[a] = da + 1
		db := deg[b]
		adj[4*b+int(db&3)] = uint16(a)
		deg[b] = db + 1
		over |= da | db
	}
	lights := 0
	for _, d := range deg {
		if d != 0 {
			lights++
		}
	}
	side := isqrt(lights)
	if !(side*side == lights && over>>2 == 0 && edges == 2*side*max(side-1, 0)) {
		// slow path: duplicate wires (or not a grid)
		for i := range adj {
			adj[i] = none
		}
		clear(deg)
		for i := 0; i < edges; i++ {
			a, b := int(ea[i]), int(eb[i])
			if a == b || rowHas(row64(adj, a), uint32(b)) {
				continue
			}
			if deg[a] >= 4 || deg[b] >= 4 {
				panic("not a grid: more than 4 wires")
			}
			adj[4*a+int(deg[a])] = uint16(b)
			deg[a]++
			adj[4*b+int(deg[b])] = uint16(a)
			deg[b]++
		}
	}
	return &Graph{adj, deg, lights}
}

func findCorner(g *Graph) int {
	for id, d := range g.Deg {
		if d == 2 {
			return id
		}
	}
	panic("no corner")
}

func commonExcept(g *Graph, a, b, except int) int {
	rb := row64(g.Adj, b)
	for k := 0; k < int(g.Deg[a]); k++ {
		w := int(g.Adj[4*a+k])
		if w != except && rowHas(rb, uint32(w)) {
			return w
		}
	}
	panic("not a grid")
}

func Part1(g Input) int64 {
	n := isqrt(g.Lights)
	if n*n != g.Lights || n%2 == 0 {
		panic("expected an odd square")
	}
	if n == 1 {
		for id, d := range g.Deg {
			if d != 0 {
				return int64(id)
			}
		}
	}
	p := findCorner(g)
	q := commonExcept(g, int(g.Adj[4*p]), int(g.Adj[4*p+1]), p)
	for step := 1; step < n/2; step++ {
		f0, f1 := -1, -1
		for i := 0; i < 4; i++ {
			w := int(g.Adj[4*q+i])
			if w != none && !rowHas(row64(g.Adj, w), uint32(p)) {
				if f0 < 0 {
					f0 = w
				} else {
					f1 = w
				}
			}
		}
		next := commonExcept(g, f0, f1, q)
		p, q = q, next
	}
	return int64(q)
}

func place(g *Graph, an []Anchor, id int) (int64, int64) {
	n := isqrt(g.Lights)
	cp := len(g.Deg)
	want := make([]int, 0, len(an)+1)
	for _, a := range an {
		want = append(want, a.ID)
	}
	want = append(want, id)
	for _, w := range want {
		if w >= cp || g.Deg[w] == 0 {
			panic("unknown light")
		}
	}
	rowOf := make([]int16, cp)
	colOf := make([]int16, cp)
	for i := range rowOf {
		rowOf[i] = -1
	}
	prev := make([]uint16, n)
	cur := make([]uint16, n)
	adj := g.Adj
	cur[0] = uint16(findCorner(g))
	if n > 1 {
		cur[1] = adj[4*int(cur[0])]
		for c := 2; c < n; c++ {
			x := int(cur[c-1])
			next := uint16(none)
			for k := 0; k < 4; k++ {
				w := adj[4*x+k]
				if w != none && w != cur[c-2] && g.Deg[w] < 4 {
					next = w
				}
			}
			cur[c] = next
		}
	}
	for c := 0; c < n; c++ {
		rowOf[cur[c]], colOf[cur[c]] = 0, int16(c)
	}
	for r := 1; r < n; r++ {
		all := true
		for _, w := range want {
			all = all && rowOf[w] >= 0
		}
		if all {
			break
		}
		prev, cur = cur, prev // cur now holds row r-2
		for c := 0; c < n; c++ {
			u := int(prev[c])
			left, right, up := uint16(none), uint16(none), uint16(none)
			if c > 0 {
				left = prev[c-1]
			}
			if c+1 < n {
				right = prev[c+1]
			}
			if r > 1 {
				up = cur[c]
			}
			down := uint16(none)
			row := adj[4*u : 4*u+4 : 4*u+4]
			for _, w := range row {
				if w != none && w != left && w != right && w != up {
					down = w
				}
			}
			cur[c] = down
		}
		for c := 0; c < n; c++ {
			rowOf[cur[c]], colOf[cur[c]] = int16(r), int16(c)
		}
	}
	o := an[0]
	for s := 0; s < 8; s++ {
		swap := s&4 != 0
		sx, sy := int64(1), int64(1)
		if s&2 != 0 {
			sx = -1
		}
		if s&1 != 0 {
			sy = -1
		}
		offset := func(light int) (int64, int64) {
			dr, dc := int64(rowOf[light]-rowOf[o.ID]), int64(colOf[light]-colOf[o.ID])
			if swap {
				return sx * dc, sy * dr
			}
			return sx * dr, sy * dc
		}
		ux, uy := offset(an[1].ID)
		dx, dy := an[1].X-o.X, an[1].Y-o.Y
		var spacing int64
		if ux != 0 {
			spacing = dx / ux
		} else if uy != 0 {
			spacing = dy / uy
		}
		if spacing <= 0 {
			continue
		}
		fits := true
		for _, a := range an {
			qx, qy := offset(a.ID)
			fits = fits && o.X+spacing*qx == a.X && o.Y+spacing*qy == a.Y
		}
		if !fits {
			continue
		}
		tx, ty := offset(id)
		return o.X + spacing*tx, o.Y + spacing*ty
	}
	panic("no orientation matches the anchors")
}

func Part2(g Input) string {
	x, y := place(g, anchors, targetID)
	b := make([]byte, 0, 24)
	b = strconv.AppendInt(b, x, 10)
	b = append(b, ',')
	b = strconv.AppendInt(b, y, 10)
	return string(b)
}
