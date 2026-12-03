package main

import (
	"fmt"
	"strings"
)

// palette is the repeating order of waypoint colours; red is at index 0.
const palette = "roygbv"

// Input is the robot program as colour indexes into palette.
type Input []int

// Parse converts the program letters to colour indexes, ignoring whitespace.
func Parse(text string) Input {
	text = strings.TrimSpace(text)
	prog := make(Input, 0, len(text))
	for _, r := range text {
		i := strings.IndexRune(palette, r)
		if i < 0 {
			panic(fmt.Sprintf("unknown colour %q", r))
		}
		prog = append(prog, i)
	}
	return prog
}

// step is the distance from colour `from` to the next waypoint of colour `to`
// (a full lap of len(palette) when the colours are equal).
func step(from, to int) int {
	n := len(palette)
	if d := (to - from + n) % n; d != 0 {
		return d
	}
	return n
}

// Part1 is the total distance travelled starting at a red waypoint.
func Part1(prog Input) int64 {
	var total int64
	pos := 0
	for _, c := range prog {
		total += int64(step(pos, c))
		pos = c
	}
	return total
}

// Part2 reorders the program greedily so that every move is as long as possible.
//
// Only colour counts matter. Standing on colour p, the best instruction is p itself (a full lap),
// so all remaining p's are consumed at once; then the next best is p-1 (distance 5), p-2 (4), …
// Each colour is drained at most once, so the loop runs at most len(palette) times.
func Part2(prog Input) int64 {
	n := len(palette)
	var counts [len(palette)]int64
	for _, c := range prog {
		counts[c]++
	}
	var total int64
	pos := 0
	for {
		total += int64(n) * counts[pos]
		counts[pos] = 0
		next := -1
		for k := 1; k < n && next < 0; k++ {
			if c := (pos - k + n) % n; counts[c] > 0 {
				next = c
			}
		}
		if next < 0 {
			return total
		}
		total += int64(step(pos, next))
		counts[next]--
		pos = next
	}
}
