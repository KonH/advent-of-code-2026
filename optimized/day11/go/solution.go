// Day 11 (optimized set): Sprawling Warehouse.
//
// Part 2 walks the program backwards from the output interval [2026, 2026], keeping the set of values as a list of
// closed intervals that is always sorted, disjoint and non-adjacent. With that invariant every backward step is
// linear in the number of intervals:
//   - unconditional add: every interval is shifted by -X (order preserved);
//   - unconditional reflect: every interval becomes [X-hi, X-lo], in reversed order (order reversed);
//   - conditional: the preimages from the "taken" region and the originals from the "skipped" region are two
//     individually ordered streams on opposite sides of Y, so they are written one after the other and only the
//     single junction between them can be adjacent (merged there). The needed source range is found by binary
//     search; for a reflection only that range is transformed.
//
// Consecutive unconditional instructions are fused into one backward map during parsing. The two scratch buffers
// are kept (capacity only) between calls so they are not allocated and zero-filled on every call.
package main

import "sort"

// Instruction is one line: acc = acc + X or acc = X - acc, executed only if the condition holds.
// cond: 0 = always, 1 = acc < Y, 2 = acc > Y.
type Instruction struct {
	x, y    int64
	reflect bool
	cond    uint8
}

// Step is a backward step; a is the shift amount / reflection constant (unconditional) or X (conditional).
type Step struct {
	a, b    int64
	reflect bool
	cond    uint8
}

// Input is the parsed program and its fused backward steps.
type Input struct {
	program  []Instruction
	backward []Step
	ok       bool
}

// Interval is closed; negInf / posInf stand for unbounded ends.
type Interval struct {
	lo, hi int64
}

// Answer is the type returned by Part1 and Part2; fold feeds it into the benchmark's anti-optimisation sink.
type Answer = int64

func fold(a Answer) int64 { return a }

const (
	item   = 2026
	negInf = -(1 << 62)
	posInf = 1 << 62
)

// ---------------------------------------------------------------------------------------------------------
// Parsing

type scanner struct {
	s []byte
	p int
}

func isSpace(c byte) bool {
	return c == ' ' || c == '\t' || c == '\n' || c == '\r' || c == '\f' || c == '\v'
}

func (sc *scanner) skip() {
	for sc.p < len(sc.s) && isSpace(sc.s[sc.p]) {
		sc.p++
	}
}

func (sc *scanner) literal(c byte) bool {
	sc.skip()
	if sc.p < len(sc.s) && sc.s[sc.p] == c {
		sc.p++
		return true
	}
	return false
}

func (sc *scanner) word(w string) bool {
	sc.skip()
	if len(sc.s)-sc.p >= len(w) && string(sc.s[sc.p:sc.p+len(w)]) == w {
		sc.p += len(w)
		return true
	}
	return false
}

func (sc *scanner) integer() (int64, bool) {
	sc.skip()
	neg := false
	if sc.p < len(sc.s) && (sc.s[sc.p] == '-' || sc.s[sc.p] == '+') {
		neg = sc.s[sc.p] == '-'
		sc.p++
	}
	if sc.p >= len(sc.s) || sc.s[sc.p] < '0' || sc.s[sc.p] > '9' {
		return 0, false
	}
	var v uint64
	for sc.p < len(sc.s) && sc.s[sc.p] >= '0' && sc.s[sc.p] <= '9' {
		v = v*10 + uint64(sc.s[sc.p]-'0')
		sc.p++
	}
	if neg {
		return -int64(v), true
	}
	return int64(v), true
}

// parseProgram follows the grammar: acc = ( acc + X | X - acc ) [ if acc (< | >) Y ]
func parseProgram(data []byte) ([]Instruction, bool) {
	sc := scanner{s: data}
	var out []Instruction
	for {
		sc.skip()
		if sc.p >= len(data) {
			return out, true
		}
		var in Instruction
		if !sc.word("acc") || !sc.literal('=') {
			return nil, false
		}
		sc.skip()
		if sc.p >= len(data) {
			return nil, false
		}
		if data[sc.p] == 'a' {
			if !sc.word("acc") || !sc.literal('+') {
				return nil, false
			}
			x, ok := sc.integer()
			if !ok {
				return nil, false
			}
			in.x = x
		} else {
			x, ok := sc.integer()
			if !ok || !sc.literal('-') || !sc.word("acc") {
				return nil, false
			}
			in.x, in.reflect = x, true
		}
		sc.skip()
		if sc.p < len(data) && data[sc.p] == 'i' {
			if !sc.word("if") || !sc.word("acc") {
				return nil, false
			}
			sc.skip()
			if sc.p >= len(data) || (data[sc.p] != '<' && data[sc.p] != '>') {
				return nil, false
			}
			in.cond = 2
			if data[sc.p] == '<' {
				in.cond = 1
			}
			sc.p++
			y, ok := sc.integer()
			if !ok {
				return nil, false
			}
			in.y = y
		}
		out = append(out, in)
	}
}

// buildBackward composes the backward maps of consecutive unconditional instructions (last instruction first).
func buildBackward(prog []Instruction) []Step {
	steps := make([]Step, 0, len(prog))
	i := len(prog) - 1
	for i >= 0 {
		in := prog[i]
		if in.cond != 0 {
			steps = append(steps, Step{a: in.x, b: in.y, reflect: in.reflect, cond: in.cond})
			i--
			continue
		}
		// current composed map: v -> v + a (no reflection) or v -> c - v
		refl := in.reflect
		a, c := -in.x, in.x
		i--
		for i >= 0 && prog[i].cond == 0 {
			nx := prog[i]
			if !nx.reflect {
				if !refl {
					a -= nx.x
				} else {
					c -= nx.x
				}
			} else if !refl {
				refl = true
				c = nx.x - a
			} else {
				refl = false
				a = nx.x - c
			}
			i--
		}
		st := Step{a: a, reflect: refl}
		if refl {
			st.a = c
		}
		steps = append(steps, st)
	}
	return steps
}

// Parse parses the program from raw bytes.
func Parse(data []byte) Input {
	prog, ok := parseProgram(data)
	if !ok {
		return Input{}
	}
	return Input{program: prog, backward: buildBackward(prog), ok: true}
}

// Run executes the whole program on one starting accumulator value.
func Run(in Input, acc int64) int64 {
	for _, ins := range in.program {
		applies := ins.cond == 0 || (ins.cond == 1 && acc < ins.y) || (ins.cond == 2 && acc > ins.y)
		if applies {
			if ins.reflect {
				acc = ins.x - acc
			} else {
				acc += ins.x
			}
		}
	}
	return acc
}

// Part1 solves part 1.
func Part1(in Input) Answer { return Run(in, item) }

// ---------------------------------------------------------------------------------------------------------
// Backward interval propagation

var scratchA, scratchB []Interval

// firstHiGe returns the first index with hi >= v.
func firstHiGe(s []Interval, v int64) int {
	lo, hi := 0, len(s)
	for lo < hi {
		m := int(uint(lo+hi) >> 1)
		if s[m].hi < v {
			lo = m + 1
		} else {
			hi = m
		}
	}
	return lo
}

// firstLoGt returns the number of intervals with lo <= v.
func firstLoGt(s []Interval, v int64) int {
	lo, hi := 0, len(s)
	for lo < hi {
		m := int(uint(lo+hi) >> 1)
		if s[m].lo <= v {
			lo = m + 1
		} else {
			hi = m
		}
	}
	return lo
}

// conditionalStep writes the backward image of s under a conditional step into d; returns (count, left length).
func conditionalStep(s, d []Interval, st Step) (int, int) {
	k := len(s)
	x, y := st.a, st.b
	n, left := 0, 0
	if st.cond == 1 {
		// left = taken region (-inf, y-1]: preimages; right = skipped region [y, +inf): originals
		thi := y - 1
		if !st.reflect {
			// mapped = s - x (ascending); prefix with mapped.lo <= thi <=> lo <= thi + x
			j := firstLoGt(s, thi+x)
			for q := 0; q < j; q++ {
				d[n] = Interval{s[q].lo - x, s[q].hi - x}
				n++
			}
			if j > 0 && d[n-1].hi > thi {
				d[n-1].hi = thi
			}
		} else {
			// mapped ascending = reversed s, mapped = (x - hi, x - lo); suffix with hi >= x - thi
			a := firstHiGe(s, x-thi)
			for q := k - 1; q >= a; q-- {
				d[n] = Interval{x - s[q].hi, x - s[q].lo}
				n++
			}
			if k > a && d[n-1].hi > thi {
				d[n-1].hi = thi
			}
		}
		left = n
		i := firstHiGe(s, y)
		if i < k {
			n += copy(d[n:], s[i:])
			if d[left].lo < y {
				d[left].lo = y
			}
		}
	} else {
		// left = skipped region (-inf, y]: originals; right = taken region [y+1, +inf): preimages
		j := firstLoGt(s, y)
		copy(d, s[:j])
		n = j
		if j > 0 && d[n-1].hi > y {
			d[n-1].hi = y
		}
		left = n
		tlo := y + 1
		if !st.reflect {
			// suffix with mapped.hi >= tlo <=> hi >= tlo + x
			i := firstHiGe(s, tlo+x)
			st0 := n
			for q := i; q < k; q++ {
				d[n] = Interval{s[q].lo - x, s[q].hi - x}
				n++
			}
			if n > st0 && d[st0].lo < tlo {
				d[st0].lo = tlo
			}
		} else {
			// prefix with lo <= x - tlo, reversed
			b := firstLoGt(s, x-tlo)
			st0 := n
			for q := b - 1; q >= 0; q-- {
				d[n] = Interval{x - s[q].hi, x - s[q].lo}
				n++
			}
			if n > st0 && d[st0].lo < tlo {
				d[st0].lo = tlo
			}
		}
	}
	return n, left
}

// propagate runs the backward propagation and returns the final intervals (view into the scratch buffer).
func propagate(in Input, target int64) []Interval {
	if cap(scratchA) < 1<<18 {
		scratchA = make([]Interval, 1<<18)
		scratchB = make([]Interval, 1<<18)
	}
	A, B := scratchA, scratchB
	A[0] = Interval{target, target}
	k := 1
	for _, st := range in.backward {
		if cap(B) < 2*k+4 {
			nc := 3*k + 6
			nA := make([]Interval, nc)
			copy(nA, A[:k])
			A, B = nA, make([]Interval, nc)
		}
		s, d := A[:k], B
		if st.cond == 0 {
			if !st.reflect {
				a := st.a
				if a == 0 {
					continue
				}
				for i := 0; i < k; i++ {
					d[i] = Interval{s[i].lo + a, s[i].hi + a}
				}
			} else {
				c := st.a
				for i := 0; i < k; i++ {
					d[i] = Interval{c - s[k-1-i].hi, c - s[k-1-i].lo}
				}
			}
			A, B = B, A
			continue
		}
		n, left := conditionalStep(s, d, st)
		if left > 0 && left < n && d[left].lo <= d[left-1].hi+1 {
			d[left-1].hi = max(d[left-1].hi, d[left].hi)
			copy(d[left:n-1], d[left+1:n])
			n--
		}
		k = n
		A, B = B, A
	}
	scratchA, scratchB = A, B
	return A[:k]
}

// propagateGeneric is the baseline algorithm, used for inputs the fast parser rejects.
func propagateGeneric(prog []Instruction, target int64) []Interval {
	set := []Interval{{target, target}}
	for idx := len(prog) - 1; idx >= 0; idx-- {
		ins := prog[idx]
		inv := func(iv Interval) Interval {
			if ins.reflect {
				return Interval{ins.x - iv.hi, ins.x - iv.lo}
			}
			return Interval{iv.lo - ins.x, iv.hi - ins.x}
		}
		var next []Interval
		for _, iv := range set {
			if ins.cond == 0 {
				next = append(next, inv(iv))
				continue
			}
			taken, skipped := Interval{negInf, ins.y - 1}, Interval{ins.y, posInf}
			if ins.cond == 2 {
				taken, skipped = Interval{ins.y + 1, posInf}, Interval{negInf, ins.y}
			}
			if m := inv(iv); max(m.lo, taken.lo) <= min(m.hi, taken.hi) {
				next = append(next, Interval{max(m.lo, taken.lo), min(m.hi, taken.hi)})
			}
			if max(iv.lo, skipped.lo) <= min(iv.hi, skipped.hi) {
				next = append(next, Interval{max(iv.lo, skipped.lo), min(iv.hi, skipped.hi)})
			}
		}
		sort.Slice(next, func(i, j int) bool {
			if next[i].lo != next[j].lo {
				return next[i].lo < next[j].lo
			}
			return next[i].hi < next[j].hi
		})
		set = set[:0]
		for _, iv := range next {
			if n := len(set); n > 0 && iv.lo <= set[n-1].hi+1 {
				set[n-1].hi = max(set[n-1].hi, iv.hi)
			} else {
				set = append(set, iv)
			}
		}
	}
	return set
}

// Preimages returns all inputs whose program output is target, as sorted disjoint intervals.
func Preimages(in Input, target int64) []Interval {
	if !in.ok {
		return propagateGeneric(in.program, target)
	}
	return append([]Interval(nil), propagate(in, target)...)
}

// Part2 counts all integer location IDs that produce item number 2026.
func Part2(in Input) Answer {
	var set []Interval
	if !in.ok {
		set = propagateGeneric(in.program, item)
	} else {
		set = propagate(in, item)
	}
	var sum int64
	for _, iv := range set {
		sum += iv.hi - iv.lo + 1
	}
	return sum
}
