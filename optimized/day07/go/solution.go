package main

// Day 7 (optimized set), same design as the C++ variant:
//   - Parse: padded copy read 8 bytes at a time; a name of <= 8 capital letters (SWAR letter test) is its own
//     64-bit key (longer names, up to 13 letters, packed base-27 with the top bit set); SWAR numbers;
//     open-addressing hash table; rules in flat slices.
//   - Part1: forward worklist (Kahn's algorithm with "any one rule is enough") with a CSR waiting list.
//   - Part2: weighted union-find with potentials merges "at"/offset rules into components (origin = extra node
//     with value 0); one equation per "between" rule over component values; sparse elimination with Markowitz
//     pivoting (bucket queue), fraction-free updates modulo 2^61-1, pivot rows dropped after use. X's variable is
//     never a pivot, so X is determined iff a row {X: c} remains; value = rhs / c as a symmetric residue.

import (
	"bytes"
	"encoding/binary"
	"math/bits"
	"strconv"
)

type Kind uint8

const (
	At Kind = iota
	Offset
	Between
)

type Manual struct {
	keys         []uint64
	slots        []int32
	shift        uint
	Names        int
	Kind         []Kind
	Target, A, B []int32
	X, Y         []int32
}

type Input = *Manual

const golden = 0x9E3779B97F4A7C15

func fold[T int64 | string](a T) int64 {
	switch v := any(a).(type) {
	case int64:
		return v
	case string:
		return int64(len(v))
	}
	return 0
}

func pack(s []byte) uint64 {
	var k uint64
	for _, c := range s {
		k = k*27 + uint64(c-'A'+1)
	}
	return k
}

func keyOf(name string) uint64 {
	if len(name) <= 8 {
		var b [8]byte
		copy(b[:], name)
		return binary.LittleEndian.Uint64(b[:])
	}
	return pack([]byte(name)) | 1<<63
}

func (m *Manual) Find(name string) int {
	key := keyOf(name)
	mask := len(m.keys) - 1
	h := int((key * golden) >> m.shift)
	for m.keys[h] != 0 {
		if m.keys[h] == key {
			return int(m.slots[h])
		}
		h = (h + 1) & mask
	}
	return -1
}

func (m *Manual) id(key uint64) int32 {
	mask := len(m.keys) - 1
	h := int((key * golden) >> m.shift)
	for {
		k := m.keys[h]
		if k == key {
			return m.slots[h]
		}
		if k == 0 {
			break
		}
		h = (h + 1) & mask
	}
	m.keys[h] = key
	m.slots[h] = int32(m.Names)
	m.Names++
	if m.Names*2 > len(m.keys) {
		oldK, oldS := m.keys, m.slots
		m.keys = make([]uint64, len(oldK)*2)
		m.slots = make([]int32, len(oldK)*2)
		m.shift--
		mask = len(m.keys) - 1
		for i, k := range oldK {
			if k != 0 {
				hh := int((k * golden) >> m.shift)
				for m.keys[hh] != 0 {
					hh = (hh + 1) & mask
				}
				m.keys[hh], m.slots[hh] = k, oldS[i]
			}
		}
	}
	return int32(m.Names - 1)
}

func Parse(text []byte) Input {
	lines := bytes.Count(text, []byte{'\n'}) + 1
	m := &Manual{keys: make([]uint64, 2048), slots: make([]int32, 2048), shift: 64 - 11,
		Kind: make([]Kind, 0, lines), Target: make([]int32, 0, lines), A: make([]int32, 0, lines),
		B: make([]int32, 0, lines), X: make([]int32, 0, lines), Y: make([]int32, 0, lines)}
	buf := make([]byte, len(text)+16)
	copy(buf, text)
	for i := len(text); i < len(buf); i++ {
		buf[i] = '\n'
	}
	end := len(text)
	p := 0
	name := func() int32 {
		w := binary.LittleEndian.Uint64(buf[p:])
		x := w - 0x4141414141414141
		mm := (x | (x + 0x6666666666666666)) & 0x8080808080808080
		l := 8
		if mm != 0 {
			l = bits.TrailingZeros64(mm) >> 3
		}
		if l == 0 {
			panic("bad name")
		}
		if l < 8 || buf[p+8]-'A' >= 26 {
			p += l
			return m.id(w & (^uint64(0) >> (64 - 8*l)))
		}
		s := p
		for buf[p]-'A' < 26 {
			p++
		}
		if p-s > 13 {
			panic("name too long")
		}
		return m.id(pack(buf[s:p]) | 1<<63)
	}
	integer := func() int32 {
		neg := buf[p] == '-'
		if buf[p] == '-' || buf[p] == '+' {
			p++
		}
		x := binary.LittleEndian.Uint64(buf[p:]) - 0x3030303030303030
		bad := (x | (x + 0x7676767676767676)) & 0x8080808080808080
		l := bits.TrailingZeros64(bad) >> 3
		if l == 0 || l > 7 {
			panic("bad number")
		}
		x <<= 64 - 8*l
		x = x*10 + x>>8
		x = ((x & 0x00FF00FF00FF00FF) * (1 + 100<<16)) >> 16
		x = ((x & 0x0000FFFF0000FFFF) * (1 + 10000<<32)) >> 32
		p += l
		if neg {
			return -int32(x)
		}
		return int32(x)
	}
	expect := func(lit string) {
		if string(buf[p:p+len(lit)]) != lit {
			panic("syntax")
		}
		p += len(lit)
	}
	for p < end {
		c := buf[p]
		if c == '\n' || c == '\r' || c == ' ' {
			p++
			continue
		}
		t := name()
		expect(" is ")
		m.Target = append(m.Target, t)
		switch buf[p] {
		case 'b':
			expect("between ")
			a := name()
			expect(" and ")
			b := name()
			m.A, m.B, m.Kind = append(m.A, a), append(m.B, b), append(m.Kind, Between)
			m.X, m.Y = append(m.X, 0), append(m.Y, 0)
		case 'a':
			expect("at ")
			x := integer()
			expect(",")
			y := integer()
			m.X, m.Y, m.Kind = append(m.X, x), append(m.Y, y), append(m.Kind, At)
			m.A, m.B = append(m.A, -1), append(m.B, -1)
		default:
			x := integer()
			expect(",")
			y := integer()
			expect(" from ")
			a := name()
			m.X, m.Y, m.A, m.Kind = append(m.X, x), append(m.Y, y), append(m.A, a), append(m.Kind, Offset)
			m.B = append(m.B, -1)
		}
	}
	return m
}

type Point struct{ X, Y int64 }

// Resolve places every location that the forward worklist reaches (ok[v] = placed).
func Resolve(m *Manual) ([]Point, []bool) {
	n := m.Names
	rules := len(m.Kind)
	start := make([]int32, n+2)
	pending := make([]int32, rules)
	queue := make([]int32, 0, rules)
	for r := 0; r < rules; r++ {
		c := int32(0)
		switch m.Kind[r] {
		case Offset:
			start[m.A[r]+2]++
			c = 1
		case Between:
			start[m.A[r]+2]++
			c = 1
			if m.B[r] != m.A[r] {
				start[m.B[r]+2]++
				c = 2
			}
		}
		pending[r] = c
		if c == 0 {
			queue = append(queue, int32(r))
		}
	}
	for v := 0; v < n; v++ {
		start[v+2] += start[v+1]
	}
	waiting := make([]int32, start[n+1])
	for r := 0; r < rules; r++ {
		if m.Kind[r] == At {
			continue
		}
		waiting[start[m.A[r]+1]] = int32(r)
		start[m.A[r]+1]++
		if m.Kind[r] == Between && m.B[r] != m.A[r] {
			waiting[start[m.B[r]+1]] = int32(r)
			start[m.B[r]+1]++
		}
	}
	pos := make([]Point, n)
	ok := make([]bool, n)
	for qi := 0; qi < len(queue); qi++ {
		r := queue[qi]
		t := m.Target[r]
		if ok[t] {
			continue
		}
		switch m.Kind[r] {
		case At:
			pos[t] = Point{int64(m.X[r]), int64(m.Y[r])}
		case Offset:
			a := pos[m.A[r]]
			pos[t] = Point{a.X + int64(m.X[r]), a.Y + int64(m.Y[r])}
		default:
			a, b := pos[m.A[r]], pos[m.B[r]]
			pos[t] = Point{(a.X + b.X) / 2, (a.Y + b.Y) / 2}
		}
		ok[t] = true
		for i := start[t]; i < start[t+1]; i++ {
			w := waiting[i]
			pending[w]--
			if pending[w] == 0 {
				queue = append(queue, w)
			}
		}
	}
	return pos, ok
}

func format(p Point) string {
	b := make([]byte, 0, 24)
	b = strconv.AppendInt(b, p.X, 10)
	b = append(b, ',')
	b = strconv.AppendInt(b, p.Y, 10)
	return string(b)
}

func Part1(m Input) string {
	id := m.Find("SHOVEL")
	if id < 0 {
		panic("no SHOVEL")
	}
	pos, ok := Resolve(m)
	if !ok[id] {
		panic("SHOVEL cannot be placed")
	}
	return format(pos[id])
}

const P = 1<<61 - 1

func mulmod(a, b uint64) uint64 {
	hi, lo := bits.Mul64(a, b)
	r := (lo & P) + (lo>>61 | hi<<3)
	if r >= P {
		r -= P
	}
	return r
}

func submod(a, b uint64) uint64 {
	if a >= b {
		return a - b
	}
	return a + P - b
}

func modp(v int64) uint64 {
	r := v % P
	if r < 0 {
		r += P
	}
	return uint64(r)
}

func powmod(a, e uint64) uint64 {
	r := uint64(1)
	for ; e > 0; e >>= 1 {
		if e&1 == 1 {
			r = mulmod(r, a)
		}
		a = mulmod(a, a)
	}
	return r
}

func symmetric(v uint64) int64 {
	s := int64(v)
	if v > P/2 {
		s = -int64(P - v)
	}
	if s > 1<<52 || s < -(1<<52) {
		panic("position is not an integer")
	}
	return s
}

// Solve returns the position of location id if the whole system determines it.
func Solve(m *Manual, id int) (Point, bool) {
	n := m.Names
	origin := n
	rules := len(m.Kind)
	parent := make([]int32, n+1)
	px := make([]int64, n+1)
	py := make([]int64, n+1)
	for v := range parent {
		parent[v] = int32(v)
	}
	path := make([]int32, 0, 64)
	find := func(v int) int {
		path = path[:0]
		for int(parent[v]) != v {
			path = append(path, int32(v))
			v = int(parent[v])
		}
		for i := len(path) - 1; i >= 0; i-- {
			u := path[i]
			pu := parent[u]
			if int(pu) != v {
				px[u] += px[pu]
				py[u] += py[pu]
			}
			parent[u] = int32(v)
		}
		return v
	}
	for r := 0; r < rules; r++ {
		if m.Kind[r] == Between {
			continue
		}
		t := int(m.Target[r])
		a := origin
		if m.Kind[r] == Offset {
			a = int(m.A[r])
		}
		rt, ra := find(t), find(a)
		if rt == ra {
			continue
		}
		parent[rt] = int32(ra)
		px[rt] = px[a] + int64(m.X[r]) - px[t]
		py[rt] = py[a] + int64(m.Y[r]) - py[t]
	}
	ro := find(origin)
	vox, voy := -px[origin], -py[origin]
	rx := find(id)
	if rx == ro {
		return Point{vox + px[id], voy + py[id]}, true
	}

	const capRow = 24
	betweens := 0
	for _, k := range m.Kind {
		if k == Between {
			betweens++
		}
	}
	varOf := make([]int32, n+1)
	for i := range varOf {
		varOf[i] = -1
	}
	vars := 0
	tv := make([]int32, betweens*capRow)
	tc := make([]uint64, betweens*capRow)
	ln := make([]uint8, betweens)
	rhsX := make([]uint64, betweens)
	rhsY := make([]uint64, betweens)
	rows := 0
	for r := 0; r < rules; r++ {
		if m.Kind[r] != Between {
			continue
		}
		nodes := [3]int{int(m.Target[r]), int(m.A[r]), int(m.B[r])}
		coefs := [3]int64{2, -1, -1}
		var rv [3]int32
		var c [3]int64
		cnt := 0
		var bx, by int64
		for k := 0; k < 3; k++ {
			v := nodes[k]
			root := find(v)
			bx -= coefs[k] * px[v]
			by -= coefs[k] * py[v]
			if root == ro {
				bx -= coefs[k] * vox
				by -= coefs[k] * voy
				continue
			}
			if varOf[root] < 0 {
				varOf[root] = int32(vars)
				vars++
			}
			vr := varOf[root]
			j := 0
			for j < cnt && rv[j] != vr {
				j++
			}
			if j == cnt {
				rv[cnt], c[cnt] = vr, 0
				cnt++
			}
			c[j] += coefs[k]
		}
		base := rows * capRow
		l := 0
		for j := 0; j < cnt; j++ {
			if c[j] != 0 {
				tv[base+l], tc[base+l] = rv[j], modp(c[j])
				l++
			}
		}
		ln[rows] = uint8(l)
		rhsX[rows], rhsY[rows] = modp(bx), modp(by)
		rows++
	}
	if varOf[rx] < 0 {
		return Point{}, false
	}
	xv := int(varOf[rx])

	occCap := 8
	occ := make([]int32, vars*occCap)
	occN := make([]int32, vars)
	occPush := func(v int, row int32) {
		if int(occN[v]) == occCap {
			bigger := make([]int32, vars*occCap*2)
			for u := 0; u < vars; u++ {
				copy(bigger[u*occCap*2:], occ[u*occCap:u*occCap+int(occN[u])])
			}
			occ, occCap = bigger, occCap*2
		}
		occ[v*occCap+int(occN[v])] = row
		occN[v]++
	}
	occRemove := func(v int, row int32) {
		b := v * occCap
		cnt := int(occN[v])
		for i := 0; i < cnt; i++ {
			if occ[b+i] == row {
				occ[b+i] = occ[b+cnt-1]
				occN[v]--
				return
			}
		}
	}
	for r := 0; r < rows; r++ {
		for j := 0; j < int(ln[r]); j++ {
			occPush(int(tv[r*capRow+j]), int32(r))
		}
	}
	maxCount := rows + 1
	head := make([]int32, maxCount+1)
	for i := range head {
		head[i] = -1
	}
	next := make([]int32, vars)
	prev := make([]int32, vars)
	bucketOf := make([]int32, vars)
	for i := range bucketOf {
		bucketOf[i] = -1
	}
	dead := make([]bool, vars)
	minBucket := maxCount
	unlink := func(v int) {
		b := bucketOf[v]
		if b < 0 {
			return
		}
		if prev[v] >= 0 {
			next[prev[v]] = next[v]
		} else {
			head[b] = next[v]
		}
		if next[v] >= 0 {
			prev[next[v]] = prev[v]
		}
		bucketOf[v] = -1
	}
	link := func(v int) {
		b := int(occN[v])
		prev[v], next[v] = -1, head[b]
		if head[b] >= 0 {
			prev[head[b]] = int32(v)
		}
		head[b], bucketOf[v] = int32(v), int32(b)
		if b < minBucket {
			minBucket = b
		}
	}
	touch := func(v int) {
		if v == xv || dead[v] {
			return
		}
		unlink(v)
		link(v)
	}
	for v := 0; v < vars; v++ {
		if v != xv {
			link(v)
		}
	}
	list := make([]int32, 0, 64)
	for {
		for minBucket <= maxCount && head[minBucket] < 0 {
			minBucket++
		}
		if minBucket > maxCount {
			break
		}
		v := int(head[minBucket])
		unlink(v)
		dead[v] = true
		c := int(occN[v])
		if c == 0 {
			continue
		}
		ob := v * occCap
		r := int(occ[ob])
		for i := 1; i < c; i++ {
			if ln[occ[ob+i]] < ln[r] {
				r = int(occ[ob+i])
			}
		}
		list = list[:0]
		for i := 0; i < c; i++ {
			if int(occ[ob+i]) != r {
				list = append(list, occ[ob+i])
			}
		}
		rb := r * capRow
		lr := int(ln[r])
		var a uint64
		for j := 0; j < lr; j++ {
			if int(tv[rb+j]) == v {
				a = tc[rb+j]
			}
		}
		for _, i32 := range list {
			i := int(i32)
			eb := i * capRow
			le := int(ln[i])
			var bc uint64
			for j := 0; j < le; j++ {
				if int(tv[eb+j]) == v {
					bc = tc[eb+j]
				}
			}
			for j := 0; j < le; j++ {
				tc[eb+j] = mulmod(tc[eb+j], a)
			}
			for k := 0; k < lr; k++ {
				vr := tv[rb+k]
				d := mulmod(bc, tc[rb+k])
				j := 0
				for j < le && tv[eb+j] != vr {
					j++
				}
				if j == le {
					if d != 0 {
						if le == capRow {
							panic("row too long")
						}
						tv[eb+le], tc[eb+le] = vr, P-d
						le++
						occPush(int(vr), i32)
						touch(int(vr))
					}
				} else {
					tc[eb+j] = submod(tc[eb+j], d)
					if tc[eb+j] == 0 {
						le--
						tv[eb+j], tc[eb+j] = tv[eb+le], tc[eb+le]
						occRemove(int(vr), i32)
						touch(int(vr))
					}
				}
			}
			ln[i] = uint8(le)
			rhsX[i] = submod(mulmod(rhsX[i], a), mulmod(bc, rhsX[r]))
			rhsY[i] = submod(mulmod(rhsY[i], a), mulmod(bc, rhsY[r]))
		}
		for j := 0; j < lr; j++ {
			occRemove(int(tv[rb+j]), int32(r))
			touch(int(tv[rb+j]))
		}
		ln[r] = 0
	}
	for r := 0; r < rows; r++ {
		if ln[r] == 1 && int(tv[r*capRow]) == xv {
			inv := powmod(tc[r*capRow], P-2)
			return Point{symmetric(mulmod(rhsX[r], inv)) + px[id], symmetric(mulmod(rhsY[r], inv)) + py[id]}, true
		}
	}
	return Point{}, false
}

func Part2(m Input) string {
	id := m.Find("X")
	if id < 0 {
		panic("no X")
	}
	p, ok := Solve(m, id)
	if !ok {
		panic("X is not determined")
	}
	return format(p)
}
