// Day 5 (optimized set). Buttons are pre-digested into integer arithmetic (no strings): append = v*10^k + A,
// division = (v*magic) >> 40 with magic = ceil(2^40/A), octal = digit extraction with shifts, digit replacement =
// v + (to-from) * (sum of 10^i over the matching digit positions). Part 1 (depth 3, <= 820 values) uses a small
// open-addressing set; part 2 is a layered BFS over the 10 000 screen values: each button is applied to a whole
// layer in one tight loop, and results are inserted branch-free through a byte "seen" table whose extra slot 10000
// (refused presses) is permanently set: order[n] = w; n += !seen[w]; seen[w] = 1.
package main

import (
	"bytes"
	"strconv"
	"strings"
)

type op uint8

const (
	opAppend op = iota
	opMultiply
	opDivide
	opReplace
	opReplaceString
	opOctal
	opBackspace
)

// Button is one microwave button.
type Button struct {
	op             op
	a, scale       int64
	magic          uint64
	from, to       int64
	fromStr, toStr string
}

// Input is the list of buttons.
type Input []Button

// Answer is the type returned by Part1 and Part2; fold feeds it into the benchmark's anti-optimisation sink.
type Answer = int64

func fold(a Answer) int64 { return a }

const (
	limit   = 9999
	refused = limit + 1
)

func parseButton(s string) Button {
	switch {
	case s == "oct":
		return Button{op: opOctal}
	case s == "bksp":
		return Button{op: opBackspace}
	case s[0] == '*':
		a, _ := strconv.ParseInt(s[1:], 10, 64)
		return Button{op: opMultiply, a: a}
	case s[0] == '/':
		a, _ := strconv.ParseInt(s[1:], 10, 64)
		if a <= 0 {
			panic("division by zero")
		}
		return Button{op: opDivide, a: a, magic: (1<<40 + uint64(a) - 1) / uint64(a)}
	}
	if f, t, ok := strings.Cut(s, "->"); ok {
		if len(f) == 1 && len(t) == 1 {
			return Button{op: opReplace, from: int64(f[0] - '0'), to: int64(t[0] - '0')}
		}
		return Button{op: opReplaceString, fromStr: f, toStr: t}
	}
	a, _ := strconv.ParseInt(s, 10, 64)
	scale := int64(1)
	for range s {
		scale *= 10
	}
	return Button{op: opAppend, a: a, scale: scale}
}

// Parse reads the [..] buttons.
func Parse(data []byte) Input {
	var in Input
	for {
		open := bytes.IndexByte(data, '[')
		if open < 0 {
			return in
		}
		close := bytes.IndexByte(data[open:], ']') + open
		in = append(in, parseButton(string(data[open+1:close])))
		data = data[close+1:]
	}
}

func press(b *Button, v int64) int64 {
	switch b.op {
	case opAppend:
		if v == 0 {
			return b.a
		}
		return v*b.scale + b.a
	case opMultiply:
		return v * b.a
	case opDivide:
		return v / b.a
	case opReplace:
		if v == 0 {
			if b.from == 0 {
				return b.to
			}
			return 0
		}
		delta := int64(0)
		for place, x := int64(1), v; x > 0; x, place = x/10, place*10 {
			if x%10 == b.from {
				delta += place
			}
		}
		return v + (b.to-b.from)*delta
	case opReplaceString:
		r, _ := strconv.ParseInt(strings.ReplaceAll(strconv.FormatInt(v, 10), b.fromStr, b.toStr), 10, 64)
		return r
	case opOctal:
		r := int64(0)
		for place := int64(1); v > 0; v, place = v>>3, place*10 {
			r += (v & 7) * place
		}
		return r
	default:
		return v / 10
	}
}

func depth(buttons Input, presses int) (sum int64, count int) {
	const capacity = 4096
	var slot [capacity]int64
	for i := range slot {
		slot[i] = -1
	}
	insert := func(v int64) bool {
		h := (uint64(v) * 0x9E3779B97F4A7C15) >> 52
		for slot[h] != -1 {
			if slot[h] == v {
				return false
			}
			h = (h + 1) & (capacity - 1)
		}
		slot[h] = v
		sum += v
		count++
		return true
	}
	insert(0)
	frontier, next := []int64{0}, make([]int64, 0, 1024)
	for range presses {
		next = next[:0]
		for _, v := range frontier {
			for i := range buttons {
				if w := press(&buttons[i], v); insert(w) {
					next = append(next, w)
				}
			}
		}
		frontier, next = next, frontier
	}
	return
}

// Part1 sums the values reachable within three presses.
func Part1(in Input) Answer {
	s, _ := depth(in, 3)
	return s
}

func clampW(w int64) uint32 {
	if w > limit || w < 0 {
		return refused
	}
	return uint32(w)
}

// applyLayer applies one button to a whole layer (the operation is fixed per loop).
func applyLayer(b *Button, layer, out []uint32) {
	out = out[:len(layer)]
	switch b.op {
	case opAppend:
		for i, v := range layer {
			w := b.a
			if v != 0 {
				w = int64(v)*b.scale + b.a
			}
			out[i] = clampW(w)
		}
	case opMultiply:
		for i, v := range layer {
			out[i] = clampW(int64(v) * b.a)
		}
	case opDivide:
		for i, v := range layer {
			out[i] = uint32((uint64(v) * b.magic) >> 40)
		}
	case opBackspace:
		for i, v := range layer {
			out[i] = v / 10
		}
	case opOctal:
		for i, v := range layer {
			out[i] = clampW(int64((v & 7) + 10*(v>>3&7) + 100*(v>>6&7) + 1000*(v>>9&7) + 10000*(v>>12&7)))
		}
	case opReplace:
		f := uint32(b.from)
		diff := b.to - b.from
		for i, v := range layer {
			d0, d1, d2, d3 := v%10, v/10%10, v/100%10, v/1000
			var delta int64
			if d0 == f {
				delta++
			}
			if v >= 10 && d1 == f {
				delta += 10
			}
			if v >= 100 && d2 == f {
				delta += 100
			}
			if v >= 1000 && d3 == f {
				delta += 1000
			}
			out[i] = clampW(int64(v) + diff*delta)
		}
	default:
		for i, v := range layer {
			out[i] = clampW(press(b, int64(v)))
		}
	}
}

// Part2 sums every value the four-digit screen can show.
func Part2(in Input) Answer {
	var seen [refused + 1]uint8
	var order, res [refused + 1]uint32
	seen[0], seen[refused] = 1, 1
	start, end, tail := 0, 1, 1
	for start < end {
		n := end - start
		for i := range in {
			applyLayer(&in[i], order[start:end], res[:])
			for _, c := range res[:n] {
				order[tail] = c
				tail += int(seen[c] ^ 1)
				seen[c] = 1
			}
		}
		start, end = end, tail
	}
	total := int64(0)
	for _, v := range order[:tail] {
		total += int64(v)
	}
	return total
}
