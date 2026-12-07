package main

import (
	"fmt"
	"maps"
	"slices"
	"strconv"
	"strings"
)

// Kind tells how a location is described.
type Kind uint8

const (
	At      Kind = iota // absolute coordinates
	Offset              // an offset from another location
	Between             // the midpoint of two other locations
)

// Rule is one instruction line "Target is …". A/B are the referenced location ids (-1 when unused), X/Y the absolute
// coordinates (At) or the offset (Offset).
type Rule struct {
	Target int
	Kind   Kind
	X, Y   int64
	A, B   int
}

// Point is a 2D location.
type Point struct{ X, Y int64 }

func (p Point) String() string { return fmt.Sprintf("%d,%d", p.X, p.Y) }

// Input maps every location name to a dense id (first-seen order) and holds all instruction lines. A location may be
// described by several rules, some unusable because they reference names that are never defined.
type Input struct {
	IDs   map[string]int
	Rules []Rule
}

// Target is the location the puzzle asks about.
const Target = "SHOVEL"

// Parse reads lines "X is at 1,2" / "Y is -2,+8 from X" / "Z is between X and Y".
func Parse(text string) Input {
	in := Input{IDs: map[string]int{}}
	id := func(name string) int {
		v, ok := in.IDs[name]
		if !ok {
			v = len(in.IDs)
			in.IDs[name] = v
		}
		return v
	}
	for line := range strings.Lines(text) {
		w := strings.Fields(line)
		if len(w) == 0 {
			continue
		}
		target := id(w[0])
		switch {
		case len(w) == 4 && w[2] == "at":
			p := parsePoint(w[3])
			in.Rules = append(in.Rules, Rule{target, At, p.X, p.Y, -1, -1})
		case len(w) == 5 && w[3] == "from":
			d := parsePoint(w[2])
			in.Rules = append(in.Rules, Rule{target, Offset, d.X, d.Y, id(w[4]), -1})
		case len(w) == 6 && w[2] == "between":
			in.Rules = append(in.Rules, Rule{target, Between, 0, 0, id(w[3]), id(w[5])})
		default:
			panic("unexpected line: " + line)
		}
	}
	return in
}

// parsePoint reads "123,456" or "-2,+8" (ParseInt accepts the sign).
func parsePoint(s string) Point {
	xs, ys, _ := strings.Cut(s, ",")
	x, _ := strconv.ParseInt(xs, 10, 64)
	y, _ := strconv.ParseInt(ys, 10, 64)
	return Point{x, y}
}

// Resolve works out every derivable location in dependency order (a worklist, like Kahn's topological sort): a rule
// fires as soon as all of its references are known, and the first rule to fire fixes its target. Unknown names and
// cycles never fire; known[i] reports whether pos[i] is valid.
func Resolve(in Input) (pos []Point, known []bool) {
	n := len(in.IDs)
	pos, known = make([]Point, n), make([]bool, n)
	pending := make([]int, len(in.Rules)) // unresolved dependencies per rule
	waiting := make([][]int, n)           // rules waiting for each location
	ready := make([]int, 0, len(in.Rules))

	for r, rule := range in.Rules {
		depend := func(loc int) { pending[r]++; waiting[loc] = append(waiting[loc], r) }
		if rule.Kind != At {
			depend(rule.A)
		}
		if rule.Kind == Between && rule.B != rule.A {
			depend(rule.B)
		}
		if pending[r] == 0 {
			ready = append(ready, r)
		}
	}

	for len(ready) > 0 {
		rule := in.Rules[ready[0]]
		ready = ready[1:]
		t := rule.Target
		if known[t] {
			continue // already fixed by another (consistent) rule
		}
		switch rule.Kind {
		case At:
			pos[t] = Point{rule.X, rule.Y}
		case Offset:
			pos[t] = Point{pos[rule.A].X + rule.X, pos[rule.A].Y + rule.Y}
		case Between:
			a, b := pos[rule.A], pos[rule.B]
			pos[t] = Point{(a.X + b.X) / 2, (a.Y + b.Y) / 2}
		}
		known[t] = true
		for _, next := range waiting[t] {
			if pending[next]--; pending[next] == 0 {
				ready = append(ready, next)
			}
		}
	}
	return pos, known
}

// Part1 returns the "x,y" coordinates of the SHOVEL.
func Part1(in Input) string {
	id, ok := in.IDs[Target]
	pos, known := Resolve(in)
	if !ok || !known[id] {
		panic("SHOVEL cannot be located")
	}
	return pos[id].String()
}

// Part2Target is the location part 2 asks about.
const Part2Target = "X"

// Frac is an exact rational number Num/Den (Den > 0, lowest terms). The values in this puzzle stay tiny (< 2^23).
type Frac struct{ Num, Den int64 }

func frac(num, den int64) Frac {
	if den < 0 {
		num, den = -num, -den
	}
	if g := gcd(max(num, -num), den); g > 1 {
		num, den = num/g, den/g
	}
	return Frac{num, den}
}

func gcd(a, b int64) int64 {
	for b != 0 {
		a, b = b, a%b
	}
	return a
}

func (a Frac) Add(b Frac) Frac { return frac(a.Num*b.Den+b.Num*a.Den, a.Den*b.Den) }
func (a Frac) Sub(b Frac) Frac { return frac(a.Num*b.Den-b.Num*a.Den, a.Den*b.Den) }
func (a Frac) Mul(b Frac) Frac { return frac(a.Num*b.Num, a.Den*b.Den) }
func (a Frac) Div(b Frac) Frac { return frac(a.Num*b.Den, a.Den*b.Num) }

// Equation is one linear equation sum(coef * pos[loc]) = (X, Y), stored sparsely (at most a handful of terms).
type Equation struct {
	Coef map[int]Frac
	X, Y Frac
}

func (e *Equation) add(loc int, v Frac) {
	old, ok := e.Coef[loc]
	if !ok {
		old = Frac{0, 1} // the zero value Frac{0, 0} is not a valid fraction
	}
	if sum := old.Add(v); sum.Num == 0 {
		delete(e.Coef, loc)
	} else {
		e.Coef[loc] = sum
	}
}

// subtract does e -= factor * o.
func (e *Equation) subtract(o *Equation, factor Frac) {
	for loc, v := range o.Coef {
		e.add(loc, Frac{0, 1}.Sub(factor.Mul(v)))
	}
	e.X, e.Y = e.X.Sub(factor.Mul(o.X)), e.Y.Sub(factor.Mul(o.Y))
}

// equation turns a rule into At: T = (x, y); Offset: T - A = (dx, dy); Between: 2T - A - B = 0.
func equation(r Rule) *Equation {
	e := &Equation{Coef: map[int]Frac{}, X: Frac{r.X, 1}, Y: Frac{r.Y, 1}}
	one := Frac{1, 1}
	minus := Frac{-1, 1}
	switch r.Kind {
	case At:
		e.add(r.Target, one)
	case Offset:
		e.add(r.Target, one)
		e.add(r.A, minus)
	case Between:
		e.add(r.Target, Frac{2, 1})
		e.add(r.A, minus)
		e.add(r.B, minus)
	}
	return e
}

// SolveAll treats every rule as a linear equation over the unknown coordinates and solves the whole system at once
// (Gauss-Jordan elimination with exact fractions; x and y share the coefficients, so every equation carries two
// right-hand sides). The system is kept fully reduced: a new equation is reduced by the existing pivot rows,
// normalised on its smallest column, and that column is eliminated from all older rows. It returns the locations
// whose coordinates are uniquely determined (rows "1 * loc = (x, y)").
func SolveAll(in Input) map[int][2]Frac {
	pivots := map[int]*Equation{} // pivot column -> reduced row
	for _, rule := range in.Rules {
		e := equation(rule)
		var cols []int
		for loc := range e.Coef {
			if _, ok := pivots[loc]; ok {
				cols = append(cols, loc)
			}
		}
		for _, loc := range cols {
			if f, ok := e.Coef[loc]; ok {
				e.subtract(pivots[loc], f)
			}
		}
		if len(e.Coef) == 0 {
			if e.X.Num != 0 || e.Y.Num != 0 {
				panic("contradictory instructions")
			}
			continue // redundant: already implied by earlier rules
		}
		pivot := slices.Min(slices.Collect(maps.Keys(e.Coef)))
		lead := e.Coef[pivot]
		for loc, v := range e.Coef {
			e.Coef[loc] = v.Div(lead)
		}
		e.X, e.Y = e.X.Div(lead), e.Y.Div(lead)
		for _, row := range pivots {
			if g, ok := row.Coef[pivot]; ok {
				row.subtract(e, g)
			}
		}
		pivots[pivot] = e
	}
	solved := map[int][2]Frac{}
	for loc, row := range pivots {
		if len(row.Coef) == 1 {
			solved[loc] = [2]Frac{row.X, row.Y}
		}
	}
	return solved
}

// Part2 returns the "x,y" coordinates of the location named X.
func Part2(in Input) string {
	id, ok := in.IDs[Part2Target]
	p, found := SolveAll(in)[id]
	if !ok || !found || p[0].Den != 1 || p[1].Den != 1 {
		panic("X cannot be located")
	}
	return fmt.Sprintf("%d,%d", p[0].Num, p[1].Num)
}
