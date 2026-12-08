package main

import "testing"

const example = "Seed: abcde\nPassword start: 60\nPassword length: 8\n"

func TestParse(t *testing.T) {
	if got, want := Parse(example), (Input{"abcde", 60, 8}); got != want {
		t.Fatalf("Parse = %+v, want %+v", got, want)
	}
}

func TestExtendExample(t *testing.T) {
	cases := map[int]string{
		4:  "abcdeacbedccaed",
		11: "abcdeacbedccaedebcaecdebcaaccdebcdeaccdebbedeaccdeacbedeaccdceacbedeacc",
	}
	for steps, want := range cases {
		if got := Extend("abcde", steps); got != want {
			t.Errorf("Extend(%d) = %s, want %s", steps, got, want)
		}
	}
}

func TestPart1Example(t *testing.T) {
	if got := Part1(Parse(example)); got != "dceacbed" {
		t.Fatalf("Part1 = %s, want dceacbed", got)
	}
}

func TestPart2Example(t *testing.T) {
	if got := Part2(Parse(example)); got != "edebcaac" {
		t.Fatalf("Part2 = %s, want edebcaac", got)
	}
}

// TestLetterAtBruteForce compares the copy-following lookup with the explicitly built string.
func TestLetterAtBruteForce(t *testing.T) {
	for _, seed := range []string{"abcde", "xyzzyq", "abcdefghijklmn"} {
		built := Extend(seed, 300)
		if got := Password(seed, 1, int64(len(built))); got != built {
			t.Fatalf("seed %s: lookup differs from brute force", seed)
		}
	}
}
