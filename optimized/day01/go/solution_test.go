package main

import (
	"fmt"
	"slices"
	"strings"
	"testing"
)

const example = "57\n57\n55\n57\n76\n78\n57\n45\n43\n78\n43\n76\n43\n78\n57\n45\n57\n76\n43\n43\n76\n"

func TestExamples(t *testing.T) {
	for _, tc := range []struct {
		name, text string
		part       func(Input) Answer
		want       int64
	}{
		{"part1", example, Part1, 186276},
		{"part2", example, Part2, 193050},
		{"part1 one line", strings.ReplaceAll(example, "\n", " "), Part1, 186276},
		{"part2 large ids", "5000 5000 70000 70000 70000 3 3 3 3 9 9", Part2, 9 * 5000 * 70000},
	} {
		if got := tc.part(Parse([]byte(tc.text))); got != tc.want {
			t.Errorf("%s = %d, want %d", tc.name, got, tc.want)
		}
	}
}

func TestFastPathMatchesGeneric(t *testing.T) {
	var b strings.Builder
	for i := range 300 {
		fmt.Fprintf(&b, "%d\n", 100+i*37%900)
	}
	text := []byte(b.String())
	fast := make([]uint32, 1024)
	if !parseFixed3(text, fast) {
		t.Fatal("fast path rejected a valid input")
	}
	if generic := parseGeneric(text, make([]uint32, 1024)); !slices.Equal(fast, generic) {
		t.Fatal("fast path and generic parser disagree")
	}
	if parseFixed3([]byte("12\n3\n"), make([]uint32, 1024)) {
		t.Fatal("fast path accepted a non-3-digit layout")
	}
}
