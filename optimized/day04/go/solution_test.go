package main

import (
	"math/rand/v2"
	"strings"
	"testing"
)

const example = "rgbrgbrgbr\n?rv\no??v???y\n??bg?v??\n??b?????\n???\n"
const example2 = "rro??\n?g\n?g???\n??r?????\n??g?\n??\nyy?v?o\n???v\nb?g??\n?y??v?or\n????r?o\n??\n?????\n?r??v?r\n"

func TestExamples(t *testing.T) {
	in := Parse([]byte(example))
	for i, want := range []int{3, 2, 5, 4, 1, 1} {
		if got := minPeriod(in.codes[in.starts[i]:], int(in.starts[i+1]-in.starts[i])); got != want {
			t.Errorf("line %d: %d, want %d", i, got, want)
		}
	}
	if got := Part1(in); got != 16 {
		t.Errorf("Part1 = %d", got)
	}
	if got := Part2(Parse([]byte(example2))); got != 16 {
		t.Errorf("Part2 = %d", got)
	}
	if got := Part1(Parse([]byte("r?b\n"))); got != 3 {
		t.Errorf("hidden conflict = %d", got)
	}
}

func TestRandomAgainstBruteForce(t *testing.T) {
	r := rand.New(rand.NewPCG(1, 2))
	var many strings.Builder
	manyWant := 0
	for k := range 600 {
		short := k >= 300
		n, period := 1+r.IntN(400), 1+r.IntN(150)
		qPct := 80
		if short {
			n, period, qPct = 1+r.IntN(12), 1+r.IntN(6), 50
		}
		base := make([]byte, period)
		for i := range base {
			base[i] = "roygbv"[r.IntN(6)]
		}
		text := make([]byte, n)
		for i := range text {
			switch {
			case r.IntN(100) < qPct:
				text[i] = '?'
			case r.IntN(100) < 2:
				text[i] = "roygbv"[r.IntN(6)]
			default:
				text[i] = base[i%period]
			}
		}
		want := max(n, 1)
	outer:
		for p := 1; p < n; p++ {
			for i := 0; i < n; i++ {
				for j := i + p; j < n; j += p {
					if text[i] != '?' && text[j] != '?' && text[i] != text[j] {
						continue outer
					}
				}
			}
			want = p
			break
		}
		if short {
			many.Write(text)
			many.WriteByte('\n')
			manyWant += want
		} else if got := Part2(Parse(text)); got != int64(want) {
			t.Errorf("%s: %d, want %d", text, got, want)
		}
	}
	if got := Part1(Parse([]byte(many.String()))); got != int64(manyWant) {
		t.Errorf("short lines: %d, want %d", got, manyWant)
	}
}
