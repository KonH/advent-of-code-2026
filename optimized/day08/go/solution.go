package main

// Day 8 (optimized set). The baseline follows the copies back letter by letter (16 letters x 3-6 hops, each with
// a square root). A run of consecutive positions inside one step's block is a copy of a run of consecutive source
// positions read backwards, so the whole password range is mapped at once: split it at block boundaries, map each
// piece to its reversed source range and recurse until the range lies inside a short prefix of the extended string
// (the seed grown to <= 64 letters on the stack), where it is copied.

import (
	"math"
	"unsafe"
)

// Input holds the seed letters (a view into the input bytes, no copy) and the password's 1-based start / length.
type Input struct {
	Seed   string
	Start  int64
	Length int64
}

// Answer is the type returned by Part1 and Part2; fold feeds it into the benchmark's anti-optimisation sink.
type Answer = string

func fold(a Answer) int64 {
	if len(a) == 0 {
		return 0
	}
	return int64(len(a)) ^ int64(a[0])<<8 ^ int64(a[len(a)-1])<<16
}

func trim(v []byte) []byte {
	for len(v) > 0 && (v[0] == ' ' || v[0] == '\r') {
		v = v[1:]
	}
	for len(v) > 0 && (v[len(v)-1] == ' ' || v[len(v)-1] == '\r') {
		v = v[:len(v)-1]
	}
	return v
}

func number(v []byte) int64 {
	if len(v) == 0 {
		panic("bad number")
	}
	var n int64
	for _, c := range v {
		if c < '0' || c > '9' {
			panic("bad number")
		}
		n = n*10 + int64(c-'0')
	}
	return n
}

// Parse reads the lines "Seed: abcde", "Password start: 60", "Password length: 8" (any order).
func Parse(data []byte) Input {
	var in Input
	for len(data) > 0 {
		line := data
		next := len(data)
		for i, c := range data {
			if c == '\n' {
				line, next = data[:i], i+1
				break
			}
		}
		data = data[next:]
		colon := -1
		for i, c := range line {
			if c == ':' {
				colon = i
				break
			}
		}
		if colon < 0 {
			continue
		}
		key, value := string(line[:colon]), trim(line[colon+1:]) // string(...) in a switch does not allocate
		switch key {
		case "Seed":
			if len(value) > 0 {
				in.Seed = unsafe.String(&value[0], len(value))
			}
		case "Password start":
			in.Start = number(value)
		case "Password length":
			in.Length = number(value)
		default:
			panic("unknown field")
		}
	}
	if len(in.Seed) < 2 || in.Start < 1 || in.Length < 0 {
		panic("bad input")
	}
	return in
}

// Part1 returns the password read directly from the extended string.
func Part1(in Input) Answer { return Password(in.Seed, in.Start, in.Length) }

// Part2Offset is how far part 2 moves the password start.
const Part2Offset int64 = 100_000_000_000_000

// Part2 reads the password 10^14 letters further on.
func Part2(in Input) Answer { return Password(in.Seed, in.Start+Part2Offset, in.Length) }

func triangle(k int64) int64 { return k * (k + 1) / 2 }

// step returns the smallest k with triangle(k) >= n (n >= 1).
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

// fill writes the letters of positions p .. p+len-1 to out[at], out[at+dir], ... grown is a prefix of the extended
// string (at least the seed) and seedLen the original seed length used by the block formula.
func fill(grown []byte, seedLen, p, n int64, out []byte, at, dir int64) {
	size := int64(len(grown))
	for n > 0 {
		if p <= size {
			m := min(n, size-p+1)
			for i := int64(0); i < m; i++ {
				out[at+i*dir] = grown[p-1+i]
			}
			p, n, at = p+m, n-m, at+m*dir
			continue
		}
		a := p - seedLen // a-th appended letter
		k := step(a)
		m := min(n, triangle(k)-a+1)             // letters left in step k's block
		src := 2*k - 1 - (a - triangle(k-1) - 1) // source of the first one; the rest descend
		fill(grown, seedLen, src-m+1, m, out, at+(m-1)*dir, -dir)
		p, n, at = p+m, n-m, at+m*dir
	}
}

// Password returns the length letters starting at 1-based position start.
func Password(seed string, start, length int64) string {
	out := make([]byte, length)
	seedLen := int64(len(seed))
	if len(seed) > 256 {
		fill([]byte(seed), seedLen, start, length, out, 0, 1)
	} else {
		// grow the seed by whole steps while it stays <= 64 letters
		var pre [256]byte
		copy(pre[:], seed)
		size, k := len(seed), 1
		for ; size+k <= 64; k++ {
			for j := 0; j < k; j++ {
				pre[size+j] = pre[2*k-2-j]
			}
			size += k
		}
		fill(pre[:size], seedLen, start, length, out, 0, 1)
	}
	if length == 0 {
		return ""
	}
	return unsafe.String(&out[0], len(out))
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
