package main

import (
	"cmp"
	"slices"
	"math"
	"strconv"
	"strings"
)

// Cond is the optional condition attached to an instruction.
type Cond uint8

const (
	Always Cond = iota
	Less
	Greater
)

// Instruction is one line: acc = acc + X or acc = X - acc, run only if the condition holds.
type Instruction struct {
	X, Y    int64
	Reflect bool
	Cond    Cond
}

// Input is the parsed program.
type Input []Instruction

const item = 2026

const (
	negInf = math.MinInt64 / 4
	posInf = math.MaxInt64 / 4
)

// Interval is a closed integer interval [Lo, Hi]; negInf / posInf stand for unbounded ends.
type Interval struct{ Lo, Hi int64 }

func intersect(a, b Interval) (Interval, bool) {
	r := Interval{max(a.Lo, b.Lo), min(a.Hi, b.Hi)}
	return r, r.Lo <= r.Hi
}

// mapThrough maps an interval through the instruction's operation; inverse selects a - X instead of a + X.
func (ins Instruction) mapThrough(iv Interval, inverse bool) Interval {
	if ins.Reflect {
		return Interval{ins.X - iv.Hi, ins.X - iv.Lo}
	}
	d := ins.X
	if inverse {
		d = -d
	}
	return Interval{iv.Lo + d, iv.Hi + d}
}

func (ins Instruction) applies(acc int64) bool {
	switch ins.Cond {
	case Less:
		return acc < ins.Y
	case Greater:
		return acc > ins.Y
	}
	return true
}

func (ins Instruction) apply(acc int64) int64 {
	if ins.Reflect {
		return ins.X - acc
	}
	return acc + ins.X
}

func mustInt(s string) int64 {
	v, err := strconv.ParseInt(s, 10, 64)
	if err != nil {
		panic(err)
	}
	return v
}

// Parse reads the program line by line.
func Parse(text string) Input {
	var program Input
	for _, line := range strings.Split(text, "\n") {
		t := strings.Fields(line)
		if len(t) == 0 {
			continue
		}
		// t: acc = acc + X [if acc < Y]   or   acc = X - acc [if acc < Y]
		var ins Instruction
		if t[2] == "acc" {
			ins.X = mustInt(t[4])
		} else {
			ins.Reflect = true
			ins.X = mustInt(t[2])
		}
		if len(t) > 5 {
			ins.Cond = Greater
			if t[len(t)-2] == "<" {
				ins.Cond = Less
			}
			ins.Y = mustInt(t[len(t)-1])
		}
		program = append(program, ins)
	}
	return program
}

// Run executes the whole program on one starting accumulator value.
func Run(program Input, acc int64) int64 {
	for _, ins := range program {
		if ins.applies(acc) {
			acc = ins.apply(acc)
		}
	}
	return acc
}

// Part1 runs the program with acc = 2026.
func Part1(in Input) int64 { return Run(in, item) }

// normalize sorts intervals and merges overlapping or adjacent ones.
func normalize(v []Interval) []Interval {
	slices.SortFunc(v, func(a, b Interval) int {
		if c := cmp.Compare(a.Lo, b.Lo); c != 0 {
			return c
		}
		return cmp.Compare(a.Hi, b.Hi)
	})
	n := 0
	for _, iv := range v {
		if n > 0 && iv.Lo <= v[n-1].Hi+1 {
			v[n-1].Hi = max(v[n-1].Hi, iv.Hi)
		} else {
			v[n] = iv
			n++
		}
	}
	return v[:n]
}

// Preimages returns all inputs whose program output is target, as disjoint intervals.
func Preimages(program Input, target int64) []Interval {
	set := []Interval{{target, target}}
	var next []Interval
	for _, ins := range slices.Backward(program) {
		next = next[:0]
		var taken, skipped Interval
		if ins.Cond == Less {
			taken, skipped = Interval{negInf, ins.Y - 1}, Interval{ins.Y, posInf}
		} else {
			taken, skipped = Interval{ins.Y + 1, posInf}, Interval{negInf, ins.Y}
		}
		for _, iv := range set {
			if ins.Cond == Always {
				next = append(next, ins.mapThrough(iv, true))
				continue
			}
			if t, ok := intersect(ins.mapThrough(iv, true), taken); ok {
				next = append(next, t)
			}
			if s, ok := intersect(iv, skipped); ok {
				next = append(next, s)
			}
		}
		set, next = normalize(next), set
	}
	return set
}

// Part2 counts all integer location IDs that produce item number 2026.
func Part2(in Input) int64 {
	var total int64
	for _, iv := range Preimages(in, item) {
		total += iv.Hi - iv.Lo + 1
	}
	return total
}
