// Day 1 (optimized set): parsing and counting are fused into one pass that fills a dense histogram
// (counts[id]); the three most / least frequent IDs are then picked in one linear scan that only does work when a
// count can enter the current top three.
package main

import (
	"encoding/binary"
	"fmt"
)

// Input is a dense histogram: counts[id] = number of occurrences of id; its length is a multiple of 16.
type Input []uint32

// Answer is the type returned by Part1 and Part2; fold feeds it into the benchmark's anti-optimisation sink.
type Answer = int64

func fold(a Answer) int64 { return a }

// Parse counts the IDs: a fast path for the real layout (one 3-digit ID per line, 4-byte records), otherwise a
// general scanner for whitespace-separated non-negative integers.
func Parse(data []byte) Input {
	counts := make([]uint32, 1024)
	if parseFixed3(data, counts) {
		return counts
	}
	clear(counts)
	return parseGeneric(data, counts)
}

// parseFixed3 decodes 4-byte records "ddd\n" with one 32-bit load each (SWAR): subtract '0' from every byte,
// validate digits and the newline, combine d0*100 + d1*10 + d2.
func parseFixed3(s []byte, counts []uint32) bool {
	if len(s)%4 != 0 {
		return false
	}
	c := (*[1024]uint32)(counts) // fixed-size array: indexing with v&1023 needs no bounds check
	var bad uint64
	i := 0
	// two records per 64-bit load
	for ; i+8 <= len(s); i += 8 {
		w := binary.LittleEndian.Uint64(s[i:]) - 0x0a3030300a303030 // digits -> 0..9, '\n' -> 0 (no borrows if valid)
		// valid iff every digit byte is <= 9 and both newline bytes became exactly 0; errors are accumulated and
		// checked once at the end (a garbage value only bumps some count, which is discarded)
		bad |= (w + 0x7676767676767676) & 0x8080808080808080
		bad |= w & 0xff000000ff000000
		c[((w&0xff)*100+(w>>8&0xff)*10+(w>>16&0xff))&1023]++
		c[((w>>32&0xff)*100+(w>>40&0xff)*10+(w>>48&0xff))&1023]++
	}
	for ; i+4 <= len(s); i += 4 {
		w := binary.LittleEndian.Uint32(s[i:]) - 0x0a303030
		bad |= uint64((w+0x76767676)&0x80808080 | w&0xff000000)
		c[((w&0xff)*100+(w>>8&0xff)*10+(w>>16&0xff))&1023]++
	}
	return bad == 0
}

func parseGeneric(s []byte, counts []uint32) []uint32 {
	for i := 0; i < len(s); {
		d := uint32(s[i]) - '0'
		if d > 9 {
			switch s[i] {
			case ' ', '\n', '\r', '\t':
				i++
				continue
			}
			panic(fmt.Sprintf("unexpected byte %q", s[i]))
		}
		v := 0
		for d <= 9 {
			v = v*10 + int(d)
			i++
			d = 255
			if i < len(s) {
				d = uint32(s[i]) - '0'
			}
		}
		if v >= len(counts) {
			grown := make([]uint32, (max(v+1, 2*len(counts))+15)&^15) // multiple of 16 for the chunked scans
			copy(grown, counts)
			counts = grown
		}
		counts[v]++
	}
	return counts
}

// Part1 multiplies the three IDs that occur most often (ties: smaller ID first). IDs are scanned in increasing
// order, so a later ID enters the top three only with a strictly larger count than the current third.
func Part1(counts Input) Answer {
	var c0, c1, c2 uint32
	var i0, i1, i2 int
	for base := 0; base+16 <= len(counts); base += 16 {
		ch := (*[16]uint32)(counts[base:])
		// branch-free maximum of 16 counts (CMOV/max tree); only chunks that can change the top three are scanned
		m := max(max(max(ch[0], ch[1]), max(ch[2], ch[3])), max(max(ch[4], ch[5]), max(ch[6], ch[7])),
			max(max(ch[8], ch[9]), max(ch[10], ch[11])), max(max(ch[12], ch[13]), max(ch[14], ch[15])))
		if m <= c2 {
			continue
		}
		for k, x := range ch {
			if x <= c2 {
				continue
			}
			i := base + k
			switch {
			case x > c0:
				c0, c1, c2, i0, i1, i2 = x, c0, c1, i, i0, i1
			case x > c1:
				c1, c2, i1, i2 = x, c1, i, i1
			default:
				c2, i2 = x, i
			}
		}
	}
	return int64(i0) * int64(i1) * int64(i2)
}

// Part2 multiplies the three IDs (that occur at all) that occur least often (ties: smaller ID first).
// 0 < x < t is tested as x-1 < t-1 with unsigned wrap-around (count 0 becomes the largest value).
func Part2(counts Input) Answer {
	c0, c1, c2 := ^uint32(0), ^uint32(0), ^uint32(0)
	var i0, i1, i2 int
	for base := 0; base+16 <= len(counts); base += 16 {
		ch := (*[16]uint32)(counts[base:])
		m := min(min(min(ch[0]-1, ch[1]-1), min(ch[2]-1, ch[3]-1)), min(min(ch[4]-1, ch[5]-1), min(ch[6]-1, ch[7]-1)),
			min(min(ch[8]-1, ch[9]-1), min(ch[10]-1, ch[11]-1)), min(min(ch[12]-1, ch[13]-1), min(ch[14]-1, ch[15]-1)))
		if m >= c2-1 {
			continue
		}
		for k, x := range ch {
			if x-1 >= c2-1 {
				continue
			}
			i := base + k
			switch {
			case x < c0:
				c0, c1, c2, i0, i1, i2 = x, c0, c1, i, i0, i1
			case x < c1:
				c1, c2, i1, i2 = x, c1, i, i1
			default:
				c2, i2 = x, i
			}
		}
	}
	return int64(i0) * int64(i1) * int64(i2)
}
