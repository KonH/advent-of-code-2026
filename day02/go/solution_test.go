package main

import "testing"

func TestPart1Examples(t *testing.T) {
	for prog, want := range map[string]int64{"obbvb": 16, "roygbv": 11, "vbgyor": 30, "vvvvvv": 35} {
		if got := Part1(Parse(prog)); got != want {
			t.Errorf("Part1(%q) = %d, want %d", prog, got, want)
		}
	}
}

func TestPart2Examples(t *testing.T) {
	cases := map[string]int64{"rybryb": 32, "vrvbvg": 33, "groovyyoyo": 55, "roygbvroygbvroygbv": 103}
	for prog, want := range cases {
		if got := Part2(Parse(prog)); got != want {
			t.Errorf("Part2(%q) = %d, want %d", prog, got, want)
		}
	}
}
