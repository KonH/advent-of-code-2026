package main

import (
	"math"
	"strconv"
	"strings"
)

// Input holds the seed letters and the 1-based position / length of the password inside the extended string.
type Input struct {
	Seed   string
	Start  int64
	Length int64
}

// Parse reads the lines "Seed: abcde", "Password start: 60", "Password length: 8" (any order).
func Parse(text string) Input {
	var in Input
	for line := range strings.Lines(text) {
		key, value, ok := strings.Cut(line, ":")
		if !ok {
			continue
		}
		value = strings.TrimSpace(value)
		switch strings.TrimSpace(key) {
		case "Seed":
			in.Seed = value
		case "Password start":
			in.Start, _ = strconv.ParseInt(value, 10, 64)
		case "Password length":
			in.Length, _ = strconv.ParseInt(value, 10, 64)
		}
	}
	return in
}

// Part1 returns the password read directly from the extended string.
func Part1(in Input) string { return Password(in.Seed, in.Start, in.Length) }

// Part2Offset is how far part 2 moves the password start.
const Part2Offset int64 = 100_000_000_000_000

// Part2 reads the password 10^14 letters further on.
func Part2(in Input) string { return Password(in.Seed, in.Start+Part2Offset, in.Length) }

// Password returns the length letters starting at 1-based position start.
func Password(seed string, start, length int64) string {
	var b strings.Builder
	b.Grow(int(length))
	for p := start; p < start+length; p++ {
		b.WriteByte(LetterAt(seed, p))
	}
	return b.String()
}

// triangle is 1 + 2 + ... + k: how many letters steps 1..k have appended.
func triangle(k int64) int64 { return k * (k + 1) / 2 }

// step returns the smallest k with triangle(k) >= n (floating-point estimate, corrected exactly).
func step(n int64) int64 {
	k := int64(math.Sqrt(2 * float64(n)))
	for triangle(k) < n {
		k++
	}
	for k > 1 && triangle(k-1) >= n {
		k--
	}
	return k
}

// LetterAt returns the letter at 1-based position of the extended string without building it: a letter appended
// by step k is a copy of an earlier letter (step k writes positions k..2k-1 in reverse), so follow the copies back
// until the position falls inside the seed.
func LetterAt(seed string, position int64) byte {
	seedLen := int64(len(seed))
	p := position
	for p > seedLen {
		n := p - seedLen           // index among all appended letters (1-based)
		k := step(n)               // the step that appended it
		j := n - triangle(k-1) - 1 // offset inside step k's block (0-based)
		p = 2*k - 1 - j
	}
	return seed[p-1]
}

// Extend builds the extended string after the given number of steps (brute force, used by the tests).
func Extend(seed string, steps int) string {
	s := []byte(seed)
	for n := 1; n <= steps; n++ {
		for i := 2*n - 1; i >= n; i-- {
			s = append(s, s[i-1])
		}
	}
	return string(s)
}
