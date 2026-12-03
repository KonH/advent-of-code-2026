package main

import (
	"math/bits"
	"strings"
)

// Input is the tree map: one bit row per map row (bit c of row r set = tree at column c).
type Input struct {
	Rows  [][]uint64
	Width int
}

// Parse packs every map row into a []uint64 bit set.
func Parse(text string) Input {
	lines := strings.Fields(text)
	in := Input{Rows: make([][]uint64, len(lines))}
	for r, line := range lines {
		in.Width = max(in.Width, len(line))
		row := make([]uint64, (len(line)+63)/64)
		for c := range len(line) {
			if line[c] == '#' {
				row[c/64] |= 1 << (c % 64)
			}
		}
		in.Rows[r] = row
	}
	return in
}

// window returns 64 bits of row starting at column 64*w+k (k may be negative): bit i of the result is
// column 64*w+k+i of row, with zeros outside the row.
func window(row []uint64, w, k int) uint64 {
	start := 64*w + k
	q, b := start>>6, uint(start&63) // arithmetic shift = floor division, so b is in [0, 63]
	word := func(i int) uint64 {
		if i < 0 || i >= len(row) {
			return 0
		}
		return row[i]
	}
	v := word(q) >> b
	if b != 0 {
		v |= word(q+1) << (64 - b)
	}
	return v
}

// squares counts squares with corners p, p+(dx,dy), p+(dx-dy,dx+dy), p+(-dy,dx) (in (column,row) coordinates)
// for every tree p. With dx >= 1 and dy >= 0 every square on the lattice has exactly one such edge vector.
// For a fixed base row r the four corner rows are fixed, so all columns are tested at once with bit-set ANDs.
func squares(in Input, dx, dy int) int64 {
	var n int64
	rows := in.Rows
	for r := 0; r+dx+dy < len(rows); r++ {
		a, b, c, d := rows[r], rows[r+dy], rows[r+dx+dy], rows[r+dx]
		for w := range a {
			n += int64(bits.OnesCount64(a[w] & window(b, w, dx) & window(c, w, dx-dy) & window(d, w, -dy)))
		}
	}
	return n
}

// Part1 counts grid-aligned squares: edge vectors (s, 0).
func Part1(in Input) int64 {
	var total int64
	for s := 1; s < min(len(in.Rows), in.Width); s++ {
		total += squares(in, s, 0)
	}
	return total
}

// Part2 counts squares at any rotation: all edge vectors (dx >= 1, dy >= 0) that fit into the map.
func Part2(in Input) int64 {
	var total int64
	limit := min(len(in.Rows), in.Width) - 1 // a square spans dx+dy rows and dx+dy columns
	for dx := 1; dx <= limit; dx++ {
		for dy := 0; dx+dy <= limit; dy++ {
			total += squares(in, dx, dy)
		}
	}
	return total
}
