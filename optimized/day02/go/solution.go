// Day 2 (optimized set): letters become colour indexes through a 256-entry table; part 1 sums step costs eight
// bytes at a time with SWAR arithmetic on uint64 words (the previous colour is just the previous byte, so there is
// no loop-carried dependency); part 2 counts each colour with a SWAR zero-byte test + popcount and then makes at
// most six greedy moves.
package main

import (
	"encoding/binary"
	"fmt"
	"math/bits"
)

// Input is the program as colour indexes 0..5: codes[0] is a sentinel 0 (the robot starts on red), the program is
// codes[1:n+1].
type Input struct {
	codes []byte
	n     int
}

// Answer is the type returned by Part1 and Part2; fold feeds it into the benchmark's anti-optimisation sink.
type Answer = int64

func fold(a Answer) int64 { return a }

const colours = 6

// codeOf maps a letter to 1 + colour index (0 = not a colour letter).
var codeOf = func() (t [256]byte) {
	for i, c := range []byte("roygbv") {
		t[c] = byte(i + 1)
	}
	return
}()

// Parse maps the letters; whitespace is skipped.
func Parse(data []byte) Input {
	codes := make([]byte, len(data)+1)
	n := 0
	for _, c := range data {
		k := codeOf[c]
		if k == 0 {
			if c == '\n' || c == '\r' || c == ' ' {
				continue
			}
			panic(fmt.Sprintf("unknown colour %q", c))
		}
		n++
		codes[n] = k - 1
	}
	return Input{codes[:n+1], n}
}

const (
	ones  = 0x0101010101010101
	highs = 0x8080808080808080
	low7  = 0x7f7f7f7f7f7f7f7f
)

func step(from, to byte) int64 {
	d := int64(to) - int64(from)
	if d <= 0 {
		d += colours
	}
	return d
}

// Part1 sums the step costs. Per byte x = cur + 6 - prev lies in 1..11 (no borrows between bytes); the cost is x,
// minus 6 when x >= 7, i.e. when x + 0x79 sets the byte's top bit.
func Part1(in Input) Answer {
	c := in.codes
	var total int64
	i := 0
	for ; i+9 <= len(c); i += 8 {
		prev := binary.LittleEndian.Uint64(c[i:])
		cur := binary.LittleEndian.Uint64(c[i+1:])
		x := cur + 6*ones - prev
		m := ((x + 0x79*ones) & highs) >> 7
		x -= m * 6
		total += int64((x * ones) >> 56) // horizontal byte sum (at most 8 * 6 = 48)
	}
	for ; i+1 < len(c); i++ {
		total += step(c[i], c[i+1])
	}
	return total
}

// zeroBytes counts the zero bytes of x exactly (no false positives from borrows).
func zeroBytes(x uint64) int {
	t := (x & low7) + low7
	return bits.OnesCount64(^(t | x | low7))
}

// Part2 is the greedy reordering: standing on colour p the best instruction is p itself (a full lap), so all
// remaining p's are consumed at once; then the next best is p-1 (distance 5), p-2 (4), ... Only counts matter.
func Part2(in Input) Answer {
	var counts [colours]int64
	prog := in.codes[1:]
	i := 0
	for ; i+8 <= len(prog); i += 8 {
		w := binary.LittleEndian.Uint64(prog[i:])
		for k := range uint64(colours) {
			counts[k] += int64(zeroBytes(w ^ k*ones))
		}
	}
	for ; i < len(prog); i++ {
		counts[prog[i]]++
	}
	var total int64
	pos := 0
	for {
		total += colours * counts[pos]
		counts[pos] = 0
		next := -1
		for k := 1; k < colours; k++ {
			if c := (pos - k + colours) % colours; counts[c] > 0 {
				next = c
				break
			}
		}
		if next < 0 {
			return total
		}
		total += step(byte(pos), byte(next))
		counts[next]--
		pos = next
	}
}
