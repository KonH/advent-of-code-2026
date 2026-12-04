package main

import "strings"

// Input holds one barcode per line: color letters r/o/y/g/b/v, '?' for an unreadable position.
type Input []string

// Parse splits the input into non-empty lines.
func Parse(text string) Input { return strings.Fields(text) }

// Fits reports whether a printer program of the given length reproduces the barcode, i.e. every
// residue class i mod period contains at most one distinct known color.
func Fits(code string, period int) bool {
	for r := range period {
		seen := byte('?')
		for i := r; i < len(code); i += period {
			c := code[i]
			switch {
			case c == '?':
			case seen == '?':
				seen = c
			case seen != c:
				return false
			}
		}
	}
	return true
}

// MinPeriod is the shortest program length; the full barcode (period = length) always fits.
func MinPeriod(code string) int {
	for p := 1; p < len(code); p++ {
		if Fits(code, p) {
			return p
		}
	}
	return max(len(code), 1)
}

// Part1 sums the shortest program lengths over all barcodes.
func Part1(in Input) int64 {
	var total int64
	for _, code := range in {
		total += int64(MinPeriod(code))
	}
	return total
}

// Part2 treats all lines as one long barcode and runs the same search on the concatenation.
func Part2(in Input) int64 { return int64(MinPeriod(strings.Join(in, ""))) }
