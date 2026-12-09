package main

import "testing"

var examples = []struct {
	name         string
	text         string
	part1, part2 int64
}{
	{"Example1", "...#..\n......\nF...F.\nL..7..\n......\n...#..\n", 290521, 662985},
	{"Example2", "F-7\n|#|\nL-J\n", 50104, 50104},
	{"Example3", "..........\n.|.F..|...\n..|....-..\n...L.F-..J\nL...#...-.\n.....-...|\n..7#L..|..\n|.........\n..||..-.-.\n..........\n", 1853455, 2663193},
}

func TestExamples(t *testing.T) {
	for _, ex := range examples {
		b := Parse(ex.text)
		if got := Part1(b); got != ex.part1 {
			t.Errorf("%s part 1: got %d, want %d", ex.name, got, ex.part1)
		}
		if got := Part2(Parse(ex.text)); got != ex.part2 {
			t.Errorf("%s part 2: got %d, want %d", ex.name, got, ex.part2)
		}
	}
}
