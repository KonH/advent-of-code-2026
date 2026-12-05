package main

import (
	"regexp"
	"strconv"
	"strings"
)

// Op is the kind of a microwave button.
type Op int

const (
	Append Op = iota
	Multiply
	Divide
	Replace
	Octal
	Backspace
)

// Button is one microwave button. A is the operand (and Scale = 10^digits(A) for Append);
// From/To are the digit strings of a replace button.
type Button struct {
	Op       Op
	A, Scale int64
	From, To string
}

// Press returns the displayed value after pressing b while the screen shows v.
func (b Button) Press(v int64) int64 {
	switch b.Op {
	case Append:
		if v == 0 {
			return b.A
		}
		return v*b.Scale + b.A
	case Multiply:
		return v * b.A
	case Divide:
		return v / b.A
	case Replace:
		w, _ := strconv.ParseInt(strings.ReplaceAll(strconv.FormatInt(v, 10), b.From, b.To), 10, 64)
		return w
	case Octal:
		return toOctalDigits(v)
	default: // Backspace
		return v / 10
	}
}

// toOctalDigits reads the base-8 digits of v as a decimal number (123 -> 173).
func toOctalDigits(v int64) int64 {
	var result int64
	for place := int64(1); v > 0; v, place = v/8, place*10 {
		result += v % 8 * place
	}
	return result
}

// Input is the list of buttons, in input order.
type Input []Button

var buttonRe = regexp.MustCompile(`\[([^\]]+)\]`)

// Parse reads buttons like "[6] [*8] [/3] [1->9] [oct] [bksp]".
func Parse(text string) Input {
	var in Input
	for _, m := range buttonRe.FindAllStringSubmatch(text, -1) {
		in = append(in, parseButton(m[1]))
	}
	return in
}

func parseButton(s string) Button {
	num := func(s string) int64 { n, _ := strconv.ParseInt(s, 10, 64); return n }
	switch {
	case s == "oct":
		return Button{Op: Octal}
	case s == "bksp":
		return Button{Op: Backspace}
	case s[0] == '*':
		return Button{Op: Multiply, A: num(s[1:])}
	case s[0] == '/':
		return Button{Op: Divide, A: num(s[1:])}
	}
	if from, to, ok := strings.Cut(s, "->"); ok {
		return Button{Op: Replace, From: from, To: to}
	}
	scale := int64(1)
	for range len(s) {
		scale *= 10
	}
	return Button{Op: Append, A: num(s), Scale: scale}
}

// Reachable returns every value reachable from 0 with at most presses presses: breadth-first search by
// layers, where only values not seen before are expanded again (an earlier value has at least as many
// presses left).
func Reachable(buttons Input, presses int) map[int64]struct{} {
	seen := map[int64]struct{}{0: {}}
	frontier, next := []int64{0}, []int64{}
	for step := 0; step < presses && len(frontier) > 0; step++ {
		next = next[:0]
		for _, v := range frontier {
			for _, b := range buttons {
				w := b.Press(v)
				if _, ok := seen[w]; !ok {
					seen[w] = struct{}{}
					next = append(next, w)
				}
			}
		}
		frontier, next = next, frontier
	}
	return seen
}

func sum(set map[int64]struct{}) int64 {
	var total int64
	for v := range set {
		total += v
	}
	return total
}

// Part1 sums every distinct value reachable in at most three presses.
func Part1(in Input) int64 { return sum(Reachable(in, 3)) }

// ScreenLimit is the largest value the four-digit screen can show; a press that would exceed it does nothing.
const ScreenLimit = 9999

// ReachableOnScreen returns which values the four-digit screen can show after any number of presses: a graph
// search over the 10 000 possible screen values (nodes) where each button is an edge.
func ReachableOnScreen(buttons Input) []bool {
	seen := make([]bool, ScreenLimit+1)
	seen[0] = true
	stack := []int64{0}
	for len(stack) > 0 {
		v := stack[len(stack)-1]
		stack = stack[:len(stack)-1]
		for _, b := range buttons {
			if w := b.Press(v); w <= ScreenLimit && !seen[w] {
				seen[w] = true
				stack = append(stack, w)
			}
		}
	}
	return seen
}

// Part2 sums every distinct value the screen can show after any number of presses.
func Part2(in Input) int64 {
	var total int64
	for v, ok := range ReachableOnScreen(in) {
		if ok {
			total += int64(v)
		}
	}
	return total
}
