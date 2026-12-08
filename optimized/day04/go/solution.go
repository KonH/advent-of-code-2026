// Day 4 (optimized set). A program of length p fits iff no two readable positions whose distance is a multiple of
// p have different colours.
//   - Part 1 (4 010 barcodes of <= 8 symbols): a barcode is one uint64 (one byte per symbol). Comparing it with
//     itself shifted by d bytes ("both readable and different") gives the conflicting distances d = 1..7 as a
//     7-bit mask (unrolled, branch-free SWAR); a constant 9 x 128 table then gives the smallest period none of
//     whose multiples conflicts.
//   - Part 2 (one barcode of 20 000 symbols): periods are rejected with AVX-512 (experimental simd/archsimd
//     package) by comparing the barcode with itself shifted by p, 64 positions per instruction, stopping at the
//     first conflict. A survivor gets the exact check f[i] = c[i] if readable else f[i-p] (last readable colour of
//     the class), 64 positions at a time.
package main

import (
	"encoding/binary"
	"fmt"
	"math/bits"
	"simd/archsimd"
)

// Input holds all barcodes as codes ('?' = 0, r o y g b v = 1..6) glued without line breaks (= part 2's barcode);
// line i is codes[starts[i]:starts[i+1]]; 128 zero bytes of slack follow the codes.
type Input struct {
	codes  []byte
	starts []int32
	size   int
}

// Answer is the type returned by Part1 and Part2; fold feeds it into the benchmark's anti-optimisation sink.
type Answer = int64

func fold(a Answer) int64 { return a }

const (
	ones = 0x0101010101010101
	high = 0x8080808080808080
	sep  = 0xFF
	bad  = 0xFE
)

// codeOf maps a byte to its code; line separators to sep, anything else to bad.
var codeOf = func() (t [256]byte) {
	for i := range t {
		t[i] = bad
	}
	t['?'] = 0
	for i, c := range []byte("roygbv") {
		t[c] = byte(i + 1)
	}
	t['\n'], t['\r'] = sep, sep
	return
}()

// answers[n*128+conflicts]: smallest p < n none of whose multiples is a conflicting distance (bit d-1), else
// max(n, 1). Input independent, built once at start-up.
var answers = func() (t [9 * 128]byte) {
	for n := range 9 {
		for conf := range 128 {
			ans := max(n, 1)
			for p := n - 1; p >= 1; p-- {
				ok := true
				for d := p; d < n; d += p {
					ok = ok && conf>>(d-1)&1 == 0
				}
				if ok {
					ans = p
				}
			}
			t[n*128+conf] = byte(ans)
		}
	}
	return
}()

// nibble tables for the vector translation: (b >> 1) & 15 separates '?' (F), r o y g b v (9 7 C 3 1 B) and the
// separators '\n' (5) / '\r' (6); one byte shuffle maps the nibble to the code, a second back to the character.
var toCodeTable = [64]byte{0xFF, 5, 0xFF, 4, 0xFF, sep, sep, 2, 0xFF, 1, 0xFF, 6, 3, 0xFF, 0xFF, 0}
var toCharTable = [64]byte{0, 'b', 0, 'g', 0, '\n', '\r', 'o', 0, 'r', 0, 'v', 'y', 0, 0, '?'}

func init() { // repeat the 16-byte tables in all four 128-bit groups (VPSHUFB works per group)
	for g := 16; g < 64; g += 16 {
		copy(toCodeTable[g:g+16], toCodeTable[:16])
		copy(toCharTable[g:g+16], toCharTable[:16])
	}
}

// Parse runs in two passes: (1) translate 64 bytes per step with byte shuffles (AVX-512), validating with the
// inverse shuffle and collecting the separator positions as bit masks; (2) compact the lines between separators
// with one 8-byte copy each (barcodes are short).
func Parse(data []byte) Input {
	n0 := len(data)
	tmp := make([]byte, n0+64)
	sepBits := make([]uint64, n0/64+1)
	toCode := archsimd.LoadUint8x64Array(&toCodeTable)
	toChar := archsimd.LoadUint8x64Array(&toCharTable)
	low4 := archsimd.BroadcastUint8x64(15)
	sepV := archsimd.BroadcastUint8x64(sep)
	i := 0
	for ; i+64 <= n0; i += 64 {
		v := archsimd.LoadUint8x64Array((*[64]byte)(data[i:]))
		nib := v.ReshapeToUint16s().ShiftAllRight(1).ReshapeToUint8s().And(low4).AsInt8x64()
		if toChar.PermuteOrZeroGrouped(nib).NotEqual(v).ToBits() != 0 {
			panic("bad symbol")
		}
		codes := toCode.PermuteOrZeroGrouped(nib)
		codes.StoreArray((*[64]byte)(tmp[i:]))
		sepBits[i/64] = codes.Equal(sepV).ToBits()
	}
	for ; i < n0; i++ {
		k := codeOf[data[i]]
		if k == bad {
			panic(fmt.Sprintf("bad symbol %q", data[i]))
		}
		tmp[i] = k
		if k == sep {
			sepBits[i/64] |= 1 << (i % 64)
		}
	}
	if n0%64 != 0 || n0 == 0 {
		sepBits[n0/64] |= 1 << (n0 % 64) // virtual separator at the end
	}
	codes := make([]byte, n0+128)
	starts := make([]int32, 0, n0/4+2)
	n, pos := 0, 0
	emit := func(end int) {
		if end > pos {
			starts = append(starts, int32(n))
			if end-pos <= 8 {
				binary.LittleEndian.PutUint64(codes[n:], binary.LittleEndian.Uint64(tmp[pos:]))
			} else {
				copy(codes[n:], tmp[pos:end])
			}
			n += end - pos
		}
		pos = end + 1
	}
	for w, m := range sepBits {
		for ; m != 0; m &= m - 1 {
			emit(w*64 + bits.TrailingZeros64(m))
		}
	}
	if pos < n0 { // input length a multiple of 64 without a final newline
		emit(n0)
	}
	clear(codes[n:])
	starts = append(starts, int32(n))
	return Input{codes, starts, n}
}

func nonZero(x uint64) uint64 { return (x + 0x7F*ones) & high } // bytes are <= 7: no carries

// conflictBits returns bit d-1 set iff the word conflicts with itself shifted by d bytes (d = 1..7); unrolled
// and branch-free. "Readable" of the shifted word is just nx shifted; [t != 0] is (t | -t) >> 63.
func conflictBits(x uint64) int {
	nx := nonZero(x)
	t1 := nx & (nx >> 8) & nonZero(x^(x>>8))
	t2 := nx & (nx >> 16) & nonZero(x^(x>>16))
	t3 := nx & (nx >> 24) & nonZero(x^(x>>24))
	t4 := nx & (nx >> 32) & nonZero(x^(x>>32))
	t5 := nx & (nx >> 40) & nonZero(x^(x>>40))
	t6 := nx & (nx >> 48) & nonZero(x^(x>>48))
	t7 := nx & (nx >> 56) & nonZero(x^(x>>56))
	return int((t1|-t1)>>63 | (t2|-t2)>>63<<1 | (t3|-t3)>>63<<2 | (t4|-t4)>>63<<3 |
		(t5|-t5)>>63<<4 | (t6|-t6)>>63<<5 | (t7|-t7)>>63<<6)
}

func pairConflict(c []byte, n, p int) bool {
	zero := archsimd.BroadcastUint8x64(0)
	i := 0
	for ; i+64+p <= n; i += 64 {
		a := archsimd.LoadUint8x64Array((*[64]byte)(c[i:]))
		b := archsimd.LoadUint8x64Array((*[64]byte)(c[i+p:]))
		m := a.NotEqual(b).And(a.NotEqual(zero)).And(b.NotEqual(zero))
		if m.ToBits() != 0 {
			return true
		}
	}
	for ; i+p < n; i++ {
		if c[i] != 0 && c[i+p] != 0 && c[i] != c[i+p] {
			return true
		}
	}
	return false
}

func fitsExact(c []byte, n, p int, f []byte) bool {
	copy(f, c[:min(p, n)])
	i := p
	if p >= 64 {
		zero := archsimd.BroadcastUint8x64(0)
		for ; i+64 <= n; i += 64 {
			cur := archsimd.LoadUint8x64Array((*[64]byte)(c[i:]))
			prev := archsimd.LoadUint8x64Array((*[64]byte)(f[i-p:]))
			readable := cur.NotEqual(zero)
			if cur.NotEqual(prev).And(readable).And(prev.NotEqual(zero)).ToBits() != 0 {
				return false
			}
			cur.IfElse(readable, prev).StoreArray((*[64]byte)(f[i:]))
		}
	}
	for ; i < n; i++ {
		prev := f[i-p]
		if c[i] != 0 && prev != 0 && c[i] != prev {
			return false
		}
		if c[i] != 0 {
			f[i] = c[i]
		} else {
			f[i] = prev
		}
	}
	return true
}

// minPeriod is the shortest program for the barcode c[:n] (c has >= 64 bytes of slack).
func minPeriod(c []byte, n int) int {
	f := make([]byte, n+64)
	for p := 1; p < n; p++ {
		if !pairConflict(c, n, p) && fitsExact(c, n, p, f) {
			return p
		}
	}
	return max(n, 1)
}

// lineWord is the barcode's word with the bytes past its length zeroed.
func lineWord(c []byte, start, n int) uint64 {
	if n == 0 {
		return 0
	}
	return binary.LittleEndian.Uint64(c[start:]) & (^uint64(0) >> (64 - 8*uint(n)))
}

// Part1 sums the shortest programs of all lines.
func Part1(in Input) Answer {
	total := 0
	c, st := in.codes, in.starts
	for l := 0; l+1 < len(st); l++ {
		start, n := int(st[l]), int(st[l+1]-st[l])
		if n > 8 {
			total += minPeriod(c[start:], n)
			continue
		}
		total += int(answers[n*128+conflictBits(lineWord(c, start, n))&127])
	}
	return int64(total)
}

// Part2 is the shortest program for all lines glued together.
func Part2(in Input) Answer { return int64(minPeriod(in.codes, in.size)) }
