package main

import (
	"strconv"
	"strings"
	"testing"
)

const example = `acc = acc + 48 if acc < 460
acc = 1538 - acc
acc = 2109 - acc if acc > 1055
acc = acc + 513
acc = acc + -8 if acc > 1554
acc = 3937 - acc
acc = 4773 - acc if acc > 2385
acc = acc + 1 if acc > 2380
acc = 4765 - acc if acc < 2382
acc = acc + -1 if acc < 2384
acc = 4769 - acc if acc < 2385
acc = acc + -359
`

func TestStatementSnippets(t *testing.T) {
	cases := []struct {
		line  string
		start int64
		want  int64
	}{
		{"acc = acc + -3", 11, 8},
		{"acc = 93 - acc", 8, 85},
		{"acc = acc + 10 if acc < 100", 90, 100},
		{"acc = acc + 10 if acc < 100", 100, 100},
	}
	for _, c := range cases {
		if got := Run(Parse(c.line), c.start); got != c.want {
			t.Errorf("%q from %d: got %d, want %d", c.line, c.start, got, c.want)
		}
	}
}

func TestPart1Example(t *testing.T) {
	if got := Part1(Parse(example)); got != 3545 {
		t.Errorf("part 1 example: got %d, want 3545", got)
	}
}

const listed = "412, 415, 416, 421, 422, 423, 424, 429, 430, 433, 438, 441, 442, 447, " +
	"448, 449, 450, 455, 456, 459, 460, 463, 464, 469, 470, 471, 472, 477, " +
	"478, 481, 486, 489, 490, 495, 496, 497, 498, 503, 504, 507"

func TestPart2Example(t *testing.T) {
	program := Parse(example)
	if got := Part2(program); got != 40 {
		t.Errorf("part 2 example: got %d, want 40", got)
	}
	var values []string
	for _, iv := range Preimages(program, item) {
		for v := iv.Lo; v <= iv.Hi; v++ {
			values = append(values, strconv.FormatInt(v, 10))
		}
	}
	if got := strings.Join(values, ", "); got != listed {
		t.Errorf("part 2 example locations: got %s", got)
	}
}

// Brute force: run every start value in a wide range and count those that end at 2026.
func TestPart2ExampleBruteForce(t *testing.T) {
	program := Parse(example)
	count := 0
	for a := int64(-100000); a <= 100000; a++ {
		if Run(program, a) == item {
			count++
		}
	}
	if count != 40 {
		t.Errorf("brute force: got %d, want 40", count)
	}
}
