package main

// Day 9 (optimized set), the C++ design without SIMD: one byte per tile (connected sides in bits 0-3, blocked
// sides in bits 4-7), the degree rule as a 256-entry table, the local rules as a branch-free work-list, and for
// part 2 the path-end rule (two ends of one partial path must not be joined unless the path holds every tile), which
// decides the whole loop on my input; a backtracking search with an undo trail remains as the fallback.

import (
	"bytes"
	"math/bits"
)

const (
	obst    = 0x80
	damaged = 0x00
	contra  = 0x8000
)

// Input is the grid with a one-tile obstruction border, flat row-major (stride = width + 2); code holds obst for
// '#' and the border, damaged for '.', otherwise the port mask (bit 0 N, 1 E, 2 S, 3 W).
type Input struct {
	height, width, stride int
	code                  []byte
}

// Answer is the type returned by Part1 and Part2; fold feeds it into the benchmark's anti-optimisation sink.
type Answer = int64

func fold(a Answer) int64 { return a }

var (
	codeOf   [256]byte
	cost     [16]int64
	act16    [256]uint16 // contra, or sides to connect | sides to block << 4
	act8     [256]byte   // the same with contradictions as 0
	mirror   [256][4]byte
	decided  [256]int32 // cost of a state if all four sides are decided, else 0
	oneConn  [256]bool  // tile with exactly one connection
	ownState [256]byte  // state of a non-damaged tile
	facing   [4][256]byte
)

func init() {
	codeOf['#'] = obst
	for ch, m := range map[byte]byte{'|': 0b0101, '-': 0b1010, 'F': 0b0110, '7': 0b1100, 'L': 0b0011, 'J': 0b1001} {
		codeOf[ch] = m
	}
	for m, c := range map[int]int64{0b0101: 2, 0b1010: 3, 0b0110: 5, 0b1100: 7, 0b0011: 11, 0b1001: 13} {
		cost[m] = c
	}
	for s := 0; s < 256; s++ {
		y, m := s&15, s>>4
		f := 15 &^ (y | m)
		py, pf := bits.OnesCount(uint(y)), bits.OnesCount(uint(f))
		switch {
		case s == 0xFF:
		case y&m != 0 || py > 2 || py+pf < 2:
			act16[s] = contra
		case py == 2 && f != 0:
			act16[s] = uint16(f << 4)
		case py+pf == 2 && f != 0:
			act16[s] = uint16(f)
		}
		if act16[s]&contra == 0 {
			act8[s] = byte(act16[s])
		}
		for d := 0; d < 4; d++ {
			o := d ^ 2
			var v byte
			if (s>>d)&1 != 0 {
				v |= 1 << o
			}
			if (s>>(d+4))&1 != 0 {
				v |= 16 << o
			}
			mirror[s][d] = v
		}
		if (s|s>>4)&15 == 15 {
			decided[s] = int32(cost[s&15])
		}
		oneConn[s] = s != 0xFF && bits.OnesCount(uint(s&15)) == 1
	}
	ownState[obst] = 0xFF
	for k := 1; k < 16; k++ {
		ownState[k] = byte(k | (15^k)<<4)
	}
	for d := 0; d < 4; d++ {
		for q := 0; q < 256; q++ {
			switch {
			case q == obst:
				facing[d][q] = 16 << d
			case q != damaged && q < 16:
				if q&(1<<(d^2)) != 0 {
					facing[d][q] = 1 << d
				} else {
					facing[d][q] = 16 << d
				}
			}
		}
	}
}

// Parse builds the bordered grid straight from the bytes (general path for ragged / CRLF input).
func Parse(data []byte) Input {
	n := len(data)
	w := bytes.IndexByte(data, '\n')
	if w < 0 {
		w = n
	}
	grid := w > 0 && (n%(w+1) == 0 || n%(w+1) == w) && bytes.IndexByte(data, '\r') < 0
	h := 0
	if grid {
		h = (n + 1) / (w + 1)
		for r := 0; r+1 < h; r++ {
			if data[r*(w+1)+w] != '\n' {
				grid = false
				break
			}
		}
	}
	if !grid {
		var rows [][]byte
		for _, line := range bytes.Split(data, []byte{'\n'}) {
			if line = bytes.Trim(line, " \r"); len(line) > 0 {
				rows = append(rows, line)
			}
		}
		width := 0
		for _, r := range rows {
			width = max(width, len(r))
		}
		in := Input{height: len(rows), width: width, stride: width + 2}
		in.code = bytes.Repeat([]byte{obst}, in.stride*(in.height+2))
		for r, row := range rows {
			for c, ch := range row {
				in.code[(r+1)*in.stride+c+1] = codeOf[ch]
			}
		}
		return in
	}
	in := Input{height: h, width: w, stride: w + 2}
	in.code = bytes.Repeat([]byte{obst}, in.stride*(h+2))
	for r := 0; r < h; r++ {
		src := data[r*(w+1) : r*(w+1)+w]
		dst := in.code[(r+1)*in.stride+1 : (r+1)*in.stride+1+w]
		for c, ch := range src {
			dst[c] = codeOf[ch]
		}
	}
	return in
}

// initialState: given pieces, obstructions and given neighbours (table lookups, no branches on the tile kind).
func initialState(in *Input, st []byte) {
	s, n, c := in.stride, len(in.code), in.code
	for i := 0; i < s; i++ {
		st[i], st[n-1-i] = 0xFF, 0xFF
	}
	for i := s; i < n-s; i++ {
		k := c[i]
		nb := facing[0][c[i-s]] | facing[1][c[i+1]] | facing[2][c[i+s]] | facing[3][c[i-1]]
		isDamaged := byte(b2i(k == damaged)) * 0xFF // 0xFF or 0, no branch on the random tile kind
		st[i] = ownState[k] | nb&isDamaged
	}
}

// localFixpoint applies the local rules until nothing changes: a branch-free work-list (apply the tile's action,
// write the mirrored bits into the four neighbours, push every neighbour whose action became non-zero).
func localFixpoint(in *Input, st []byte, stack []int32, queued []byte) {
	s, n := in.stride, len(in.code)
	off := [4]int{-s, 1, s, -1}
	top := 0
	for i := s; i < n-s; i++ {
		c := b2i(act8[st[i]] != 0)
		stack[top] = int32(i)
		top += c
		queued[i] = byte(c)
	}
	for top > 0 {
		top--
		i := int(stack[top])
		queued[i] = 0
		a := act8[st[i]]
		st[i] |= a
		mi := &mirror[a]
		for d := 0; d < 4; d++ {
			j := i + off[d]
			st[j] |= mi[d]
			c := b2i(act8[st[j]] != 0 && queued[j] == 0 && a != 0)
			stack[top] = int32(j)
			top += c
			queued[j] |= byte(c)
		}
	}
}

func b2i(b bool) int {
	if b {
		return 1
	}
	return 0
}

// boardCost: Σ cost × (1 + row + 1000 × column) over decided tiles, per row (1 + row) Σ cost + 1000 Σ cost × column.
func boardCost(in *Input, st []byte) int64 {
	var total int64
	for r := 0; r < in.height; r++ {
		row := st[(r+1)*in.stride+1 : (r+1)*in.stride+1+in.width]
		var s1, s2 int32
		for c, v := range row {
			x := decided[v]
			s1 += x
			s2 += x * int32(c)
		}
		total += int64(1+r)*int64(s1) + 1000*int64(s2)
	}
	return total
}

// Part1 solves part 1.
func Part1(in Input) Answer {
	n := len(in.code)
	st := make([]byte, n)
	stack := make([]int32, n+4)
	queued := make([]byte, n)
	initialState(&in, st)
	localFixpoint(&in, st, stack, queued)
	return boardCost(&in, st)
}

type change struct{ idx, old int32 } // idx < n → st, < 2n → end, else length

type loop struct {
	in      *Input
	s, n    int
	off     [4]int
	st      []byte
	end, ln []int32
	stack   []int32
	queued  []byte
	top     int
	tiles   int32
	record  bool
	trail   []change
	answer  int64
}

// Part2 solves part 2.
func Part2(in Input) Answer {
	n := len(in.code)
	l := &loop{in: &in, s: in.stride, n: n, st: make([]byte, n), end: make([]int32, n), ln: make([]int32, n),
		stack: make([]int32, n+4), queued: make([]byte, n)}
	l.off = [4]int{-l.s, 1, l.s, -1}
	return l.solve()
}

func (l *loop) solve() int64 {
	s, n, st := l.s, l.n, l.st
	initialState(l.in, st)
	localFixpoint(l.in, st, l.stack, l.queued)
	var connected int32
	ends := make([]int32, 0, n/8)
	for i, v := range st {
		if act16[v]&contra != 0 {
			return 0 // contradiction: not a valid board
		}
		if v != 0xFF {
			l.tiles++
			if v&15 != 0 {
				connected++
			}
			if oneConn[v] {
				ends = append(ends, int32(i))
			}
		}
	}
	l.walkPaths(ends)
	var covered int32
	for _, e := range ends {
		if l.end[e] > e {
			covered += l.ln[e]
		}
	}
	if covered != connected {
		return l.closedLoop(connected)
	}
	// Path-end rule for the paths found: two ends of one path that are neighbours must not be connected.
	for _, e := range ends {
		i, f := int(e), int(l.end[e])
		if f <= i || l.ln[i] >= l.tiles {
			continue
		}
		d := -1
		if f-i == 1 {
			d = 1
		} else if f-i == s {
			d = 2
		}
		if d >= 0 && (st[i]|st[i]>>4)&(1<<d) == 0 && !l.setSide(i, d, false) {
			return 0
		}
	}
	if !l.propagate() {
		return 0
	}
	l.record = true
	if l.search(s) {
		return l.answer
	}
	return 0
}

// walkPaths walks every path end to end with eight walkers side by side (one hop is a dependency chain); a walker
// at its far end stores partner end and length at both ends and takes the next unvisited end.
func (l *loop) walkPaths(ends []int32) {
	const W = 8
	st := l.st
	done := make([]bool, l.n)
	off5 := [5]int{l.off[0], l.off[1], l.off[2], l.off[3], 0}
	var wStart, wCur, wIn, wLen [W]int
	k, active := 0, 0
	start := func(w int) bool {
		for k < len(ends) && done[ends[k]] {
			k++
		}
		if k == len(ends) {
			wStart[w], wCur[w], wIn[w], wLen[w] = 0, 0, 15, 0 // parked: every side counts as "came in"
			return false
		}
		e := int(ends[k])
		k++
		d0 := bits.TrailingZeros8(st[e] & 15)
		done[e] = true
		wStart[w], wCur[w], wIn[w], wLen[w] = e, e+off5[d0], 1<<(d0^2), 2
		return true
	}
	for w := 0; w < W; w++ {
		active += b2i(start(w))
	}
	for active > 0 {
		for w := 0; w < W; w++ {
			rest := uint(st[wCur[w]]&15) &^ uint(wIn[w])
			if rest != 0 {
				wCur[w] += off5[bits.TrailingZeros(rest)&7]
				wIn[w] = int((rest<<2 | rest>>2) & 15)
				wLen[w]++
			} else if wIn[w] != 15 {
				a, b := wStart[w], wCur[w]
				done[b] = true
				l.end[a], l.end[b] = int32(b), int32(a)
				l.ln[a], l.ln[b] = int32(wLen[w]), int32(wLen[w])
				if !start(w) {
					active--
				}
			}
		}
	}
}

// closedLoop: a closed loop among the known connections is only valid if it is the complete answer.
func (l *loop) closedLoop(connected int32) int64 {
	if connected != l.tiles {
		return 0
	}
	start := -1
	for i, v := range l.st {
		if v != 0xFF {
			if bits.OnesCount8(v&15) != 2 {
				return 0
			}
			if start < 0 {
				start = i
			}
		}
	}
	cur, came, count := start, uint8(0), int32(0)
	for {
		d := bits.TrailingZeros8(l.st[cur] & 15 &^ came)
		cur += l.off[d]
		came = 1 << (d ^ 2)
		count++
		if cur == start {
			break
		}
	}
	if count != l.tiles {
		return 0
	}
	return boardCost(l.in, l.st)
}

func (l *loop) setSt(i int, v byte) {
	if l.record {
		l.trail = append(l.trail, change{int32(i), int32(l.st[i])})
	}
	l.st[i] = v
}

func (l *loop) setEnd(i int, v int32) {
	if l.record {
		l.trail = append(l.trail, change{int32(l.n + i), l.end[i]})
	}
	l.end[i] = v
}

func (l *loop) setLen(i int, v int32) {
	if l.record {
		l.trail = append(l.trail, change{int32(2*l.n + i), l.ln[i]})
	}
	l.ln[i] = v
}

func (l *loop) push(i int) {
	if l.queued[i] == 0 && act16[l.st[i]] != 0 {
		l.queued[i] = 1
		l.stack[l.top] = int32(i)
		l.top++
	}
}

func (l *loop) clearStack() {
	for l.top > 0 {
		l.top--
		l.queued[l.stack[l.top]] = 0
	}
}

// join does the path bookkeeping for a new connection a-b; a tile with one connection now was a path of its own.
func (l *loop) join(a, b int) bool {
	soloA, soloB := bits.OnesCount8(l.st[a]&15) == 1, bits.OnesCount8(l.st[b]&15) == 1
	ea, eb := a, b
	la, lb := int32(1), int32(1)
	if !soloA {
		ea, la = int(l.end[a]), l.ln[a]
	}
	if !soloB {
		eb, lb = int(l.end[b]), l.ln[b]
	}
	if ea == b {
		return l.ln[a] == l.tiles // closes a loop: only the loop through every tile
	}
	ln := la + lb
	l.setEnd(ea, int32(eb))
	l.setEnd(eb, int32(ea))
	l.setLen(ea, ln)
	l.setLen(eb, ln)
	if ln < l.tiles {
		d := -1
		switch eb - ea {
		case 1:
			d = 1
		case -1:
			d = 3
		case l.s:
			d = 2
		case -l.s:
			d = 0
		}
		if d >= 0 && (l.st[ea]|l.st[ea]>>4)&(1<<d) == 0 {
			return l.setSide(ea, d, false)
		}
	}
	return true
}

func (l *loop) setSide(i, d int, connect bool) bool {
	j, o := i+l.off[d], d^2
	vi, vj := l.st[i], l.st[j]
	if connect {
		if vi&(16<<d) != 0 || vj&(16<<o) != 0 || bits.OnesCount8(vi&15) >= 2 || bits.OnesCount8(vj&15) >= 2 {
			return false
		}
		l.setSt(i, vi|1<<d)
		l.setSt(j, vj|1<<o)
		l.push(i)
		l.push(j)
		return l.join(i, j)
	}
	if vi&(1<<d) != 0 || vj&(1<<o) != 0 {
		return false
	}
	l.setSt(i, vi|16<<d)
	l.setSt(j, vj|16<<o)
	l.push(i)
	l.push(j)
	return true
}

func (l *loop) propagate() bool {
	for l.top > 0 {
		l.top--
		i := int(l.stack[l.top])
		l.queued[i] = 0
		a := act16[l.st[i]]
		if a == 0 {
			continue
		}
		if a&contra != 0 {
			l.clearStack()
			return false
		}
		for b := uint(a|a>>4) & 15; b != 0; b &= b - 1 {
			d := bits.TrailingZeros(b)
			if (l.st[i]|l.st[i]>>4)&(1<<d) != 0 {
				continue // decided meanwhile (by a join)
			}
			if !l.setSide(i, d, (a>>d)&1 != 0) {
				l.clearStack()
				return false
			}
		}
	}
	return true
}

func (l *loop) undo(mark int) {
	n := int32(l.n)
	for k := len(l.trail) - 1; k >= mark; k-- {
		c := l.trail[k]
		switch {
		case c.idx < n:
			l.st[c.idx] = byte(c.old)
		case c.idx < 2*n:
			l.end[c.idx-n] = c.old
		default:
			l.ln[c.idx-2*n] = c.old
		}
	}
	l.trail = l.trail[:mark]
}

// search: depth-first over the sides left unknown (east / south, row-major from `from`).
func (l *loop) search(from int) bool {
	i := from
	for i < l.n-l.s && ^(l.st[i]|l.st[i]>>4)&6 == 0 {
		i++
	}
	if i == l.n-l.s {
		l.answer = boardCost(l.in, l.st)
		return true
	}
	d := 2
	if ^(l.st[i]|l.st[i]>>4)&2 != 0 {
		d = 1
	}
	mark := len(l.trail)
	for _, connect := range [2]bool{true, false} {
		if l.setSide(i, d, connect) && l.propagate() && l.search(i) {
			return true
		}
		l.clearStack()
		l.undo(mark)
	}
	return false
}
