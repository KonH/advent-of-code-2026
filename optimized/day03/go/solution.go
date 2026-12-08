// Day 3 (optimized set): fix one corner on a tree instead of sweeping every edge vector over every row.
// With corner p = (x, y) and edge vector (dx, dy), dx >= 1, dy >= 0, the other corners are
// q = (x+dx, y+dy) on row y+dy, c3 = (x+dx-dy, y+dx+dy) on diagonal col-row = x-y-2dy (independent of dx) and
// c4 = (x-dy, y+dx) on column x-dy; so for a fixed tree and dy all dx are tested at once by ANDing the row, column
// and diagonal bit windows that start just after the tree and counting the bits. Windows are unaligned 64-bit
// loads through unsafe pointers (56 usable bits each), which also removes bounds checks from the hot loop.
package main

import (
	"bytes"
	"math/bits"
	"unsafe"
)

const (
	maxSide = 255
	stride  = 80 // bytes per bit set: 256 bits + room for a window that starts near the end
)

// Input holds the map as zero-padded bit sets (stride bytes each).
type Input struct {
	width, height int
	rows          []byte   // rows[r]: bit c = tree at (c, r)
	cols          []byte   // cols[c]: bit r = tree at (c, r)
	diags         []byte   // diags[c-r+height-1]: bit r = tree at (c, r)
	trees         []uint16 // (r << 8) | c
}

// Answer is the type returned by Part1 and Part2; fold feeds it into the benchmark's anti-optimisation sink.
type Answer = int64

func fold(a Answer) int64 { return a }

// Parse builds the row, column and diagonal bit sets and the tree list.
func Parse(data []byte) Input {
	var lines [][]byte
	for len(data) > 0 {
		line := data
		if i := bytes.IndexByte(data, '\n'); i >= 0 {
			line, data = data[:i], data[i+1:]
		} else {
			data = nil
		}
		line = bytes.TrimSuffix(line, []byte{'\r'})
		if len(line) > 0 {
			lines = append(lines, line)
		}
	}
	in := Input{height: len(lines)}
	for _, l := range lines {
		in.width = max(in.width, len(l))
	}
	if in.width > maxSide || in.height > maxSide {
		panic("map larger than maxSide")
	}
	in.rows = make([]byte, in.height*stride)
	in.cols = make([]byte, in.width*stride)
	in.diags = make([]byte, (in.width+in.height)*stride)
	in.trees = make([]uint16, 0, 2048)
	h := in.height
	for r, line := range lines {
		row := in.rows[r*stride:]
		for c, b := range line {
			if b != '#' {
				continue
			}
			row[c>>3] |= 1 << (c & 7)
			in.trees = append(in.trees, uint16(r<<8|c))
			in.cols[c*stride+r>>3] |= 1 << (r & 7)
			in.diags[(c-r+h-1)*stride+r>>3] |= 1 << (r & 7)
		}
	}
	return in
}

// window returns bits [bit, bit+56) of the bit set starting at p.
func window(p unsafe.Pointer, bit int) uint64 {
	return *(*uint64)(unsafe.Add(p, bit>>3)) >> (bit & 7)
}

func low(m uint64, n int) uint64 { return m & (1<<uint(n) - 1) } // n <= 56

// countRun counts the dx in [1, len] whose three remaining corners are trees. Two chunks are always evaluated
// (the second masked to zero width when len <= 56) to keep the hot loop free of data-dependent branches.
func countRun(a unsafe.Pointer, sa int, b unsafe.Pointer, sb int, c unsafe.Pointer, sc int, n int) int {
	m0 := window(a, sa) & window(b, sb) & window(c, sc)
	m1 := window(a, sa+56) & window(b, sb+56) & window(c, sc+56)
	cnt := bits.OnesCount64(low(m0, min(56, n))) + bits.OnesCount64(low(m1, min(max(n-56, 0), 56)))
	for k := 112; k < n; k += 56 {
		cnt += bits.OnesCount64(low(window(a, sa+k)&window(b, sb+k)&window(c, sc+k), min(56, n-k)))
	}
	return cnt
}

// Part1 counts the grid-aligned squares (dy = 0).
func Part1(in Input) Answer {
	rows, cols, diags := unsafe.Pointer(&in.rows[0]), unsafe.Pointer(&in.cols[0]), unsafe.Pointer(&in.diags[0])
	total := 0
	for _, t := range in.trees {
		x, y := int(t&0xFF), int(t>>8)
		n := min(in.width-1-x, in.height-1-y)
		if n <= 0 {
			continue
		}
		total += countRun(unsafe.Add(rows, y*stride), x+1, unsafe.Add(cols, x*stride), y+1,
			unsafe.Add(diags, (x-y+in.height-1)*stride), y+1, n)
	}
	return int64(total)
}

// Part2 counts the squares at any rotation: every tree as the corner whose edge vector has dx >= 1, dy >= 0.
func Part2(in Input) Answer {
	w, h := in.width, in.height
	rows, cols, diags := unsafe.Pointer(&in.rows[0]), unsafe.Pointer(&in.cols[0]), unsafe.Pointer(&in.diags[0])
	total := 0
	for _, t := range in.trees {
		x, y := int(t&0xFF), int(t>>8)
		if x >= w-1 {
			continue
		}
		// column x-dy, diagonal x-y-2dy and row y+dy+1 must exist
		dyMax := min(x, h-2-y, (x-y+h-1)/2)
		row := unsafe.Add(rows, y*stride)
		col := unsafe.Add(cols, x*stride)
		diag := unsafe.Add(diags, (x-y+h-1)*stride)
		for dy := 0; dy <= dyMax; dy++ {
			total += countRun(row, x+1, col, y+1, diag, y+dy+1, min(w-1-x, h-1-y-dy))
			row, col, diag = unsafe.Add(row, stride), unsafe.Add(col, -stride), unsafe.Add(diag, -2*stride)
		}
	}
	return int64(total)
}
