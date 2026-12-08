package main

import "testing"

func TestExamples(t *testing.T) {
	for _, tc := range []struct {
		prog string
		part func(Input) Answer
		want int64
	}{
		{"obbvb", Part1, 16}, {"roygbv", Part1, 11}, {"vbgyor", Part1, 30}, {"vvvvvv", Part1, 35},
		{"ob b\nvb\n", Part1, 16},
		{"rybryb", Part2, 32}, {"vrvbvg", Part2, 33}, {"groovyyoyo", Part2, 55}, {"roygbvroygbvroygbv", Part2, 103},
	} {
		if got := tc.part(Parse([]byte(tc.prog))); got != tc.want {
			t.Errorf("%q = %d, want %d", tc.prog, got, tc.want)
		}
	}
}

func TestLongProgramMatchesScalar(t *testing.T) {
	var prog []byte
	var want1 int64
	var counts [6]int
	prev := byte(0)
	for i := range 1000 {
		c := byte((i*7 + i/3) % 6)
		prog = append(prog, "roygbv"[c])
		want1 += step(prev, c)
		prev = c
		counts[c]++
	}
	if got := Part1(Parse(prog)); got != want1 {
		t.Errorf("Part1 = %d, want %d", got, want1)
	}
	if zeroBytes(0x0001000100000100) != 5 {
		t.Error("zeroBytes")
	}
}
