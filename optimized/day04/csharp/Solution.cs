using System.Numerics;
using System.Runtime.CompilerServices;
using System.Runtime.InteropServices;
using System.Runtime.Intrinsics;
using System.Runtime.Intrinsics.X86;

namespace AoC2026.Day04;

/// <summary>All barcodes as codes ('?' = 0, r o y g b v = 1..6) glued without line breaks (= part 2's barcode);
/// line i is <c>Codes[Starts[i]..Starts[i + 1]]</c>; 128 zero bytes of slack follow the codes.</summary>
public sealed class Input(byte[] codes, int[] starts, int lines, int size)
{
    public readonly byte[] Codes = codes;
    public readonly int[] Starts = starts;
    public readonly int Lines = lines;
    public readonly int Size = size;
}

/// <summary>
/// Day 4 (optimized set). A program of length p fits iff no two readable positions whose distance is a multiple of
/// p have different colours. Part 1: each barcode (≤ 8 symbols) is one ulong; comparing it with itself shifted by d
/// bytes (SWAR "both readable and different") gives a bit mask of conflicting distances, and the answer is the
/// smallest p none of whose multiples conflicts. Part 2: periods are rejected with AVX-512 by comparing the barcode
/// with itself shifted by p, 64 positions per instruction; a survivor gets the exact class-wise check
/// f[i] = c[i] ≠ 0 ? c[i] : f[i − p], vectorised 64 positions at a time.
/// </summary>
public static unsafe class Solution
{
    private const ulong Ones = 0x0101010101010101UL, High = 0x8080808080808080UL;

    // (c >> 1) & 15 separates '?' (F) and r o y g b v (9 7 C 3 1 B); \n and \r map to nibbles 5 and 6.
    private static ReadOnlySpan<byte> ToCode => [0xFF, 5, 0xFF, 4, 0xFF, 0xFF, 0xFF, 2, 0xFF, 1, 0xFF, 6, 3, 0xFF, 0xFF, 0];
    private static ReadOnlySpan<byte> ToChar => [0, (byte)'b', 0, (byte)'g', 0, (byte)'\n', (byte)'\r', (byte)'o', 0, (byte)'r', 0, (byte)'v', (byte)'y', 0, 0, (byte)'?'];

    // Answer[n * 128 + (conflict bits for d = 1..7)]: smallest p < n none of whose multiples conflicts, else
    // max(n, 1). A constant 1 KB table (input independent), so part 1 has no loop over periods.
    private static readonly byte[] Answer = BuildAnswers();

    private static byte[] BuildAnswers()
    {
        var t = new byte[9 * 128];
        for (var n = 0; n <= 8; n++)
            for (var conf = 0; conf < 128; conf++)
            {
                var ans = Math.Max(n, 1);
                for (var p = n - 1; p >= 1; p--)
                {
                    var ok = true;
                    for (var d = p; d < n; d += p) ok &= (conf >> (d - 1) & 1) == 0;
                    if (ok) ans = p;
                }
                t[n * 128 + conf] = (byte)ans;
            }
        return t;
    }

    /// <summary>Two passes: (1) translate every byte in place-order with a byte shuffle, 64 per step (newlines become
    /// 0xFF), validating with the inverse shuffle; (2) compact the lines with one 8-byte copy each.</summary>
    public static Input Parse(ReadOnlySpan<byte> data)
    {
        var len = data.Length;
        var tmp = GC.AllocateUninitializedArray<byte>(len + 64);
        var i = 0;
        fixed (byte* s = data)
        fixed (byte* t = tmp)
        {
            if (Avx512BW.IsSupported)
            {
                var toCode = Vector512.Create(Vector128.Create(ToCode));
                var toChar = Vector512.Create(Vector128.Create(ToChar));
                var low4 = Vector512.Create((byte)15);
                for (; i + 64 <= len; i += 64)
                {
                    var v = Vector512.Load(s + i);
                    var nib = (v >>> 1) & low4;
                    if (Avx512BW.Shuffle(toChar, nib) != v) throw new FormatException("bad symbol");
                    Avx512BW.Shuffle(toCode, nib).Store(t + i);
                }
            }
            for (; i < len; i++)
            {
                var nib = (s[i] >> 1) & 15;
                if (ToChar[nib] != s[i]) throw new FormatException("bad symbol");
                t[i] = ToCode[nib];
            }
        }
        var codes = new byte[len + 128];
        var starts = GC.AllocateUninitializedArray<int>(len / 2 + 2);
        int n = 0, lines = 0;
        fixed (byte* t = tmp)
        fixed (byte* o = codes)
        {
            // separators (0xFF after translation) found 64 at a time; every segment between two is one line
            var ff = Vector512.Create((byte)0xFF);
            var pos = 0;
            for (var c0 = 0; c0 < len; c0 += 64)
            {
                var sep = Vector512.Equals(Vector512.Load(t + c0), ff).ExtractMostSignificantBits();
                if (len - c0 < 64) sep = (sep & ((1UL << (len - c0)) - 1)) | (1UL << (len - c0)); // end of input
                for (; sep != 0; sep &= sep - 1)
                {
                    var end = c0 + BitOperations.TrailingZeroCount(sep);
                    if (end > pos)
                    {
                        starts[lines++] = n;
                        if (end - pos <= 8) Unsafe.WriteUnaligned(o + n, Unsafe.ReadUnaligned<ulong>(t + pos));
                        else Buffer.MemoryCopy(t + pos, o + n, end - pos, end - pos);
                        n += end - pos;
                    }
                    pos = end + 1;
                }
            }
            if (len % 64 == 0 && pos < len) // last line without a trailing newline, input a multiple of 64
            {
                starts[lines++] = n;
                Buffer.MemoryCopy(t + pos, o + n, len - pos, len - pos);
                n += len - pos;
            }
            new Span<byte>(o + n, 128).Clear(); // the 8-byte copies may have spilled past the end
        }
        starts[lines] = n;
        return new Input(codes, starts, lines, n);
    }

    [MethodImpl(MethodImplOptions.AggressiveInlining)]
    private static ulong NonZero(ulong x) => (x + 0x7F * Ones) & High; // bytes are ≤ 7: no carries

    /// <summary>Conflict bits for distances 1..7 (bit d − 1) of a barcode word; branch-free.</summary>
    [MethodImpl(MethodImplOptions.AggressiveInlining)]
    private static int ConflictBits(ulong x)
    {
        var nx = NonZero(x);
        var conf = 0;
        for (var d = 1; d < 8; d++) // unrolled by the JIT/ILC; bytes past the length are 0 and never conflict
        {
            var y = x >> (8 * d);
            conf |= ((nx & NonZero(y) & NonZero(x ^ y)) != 0 ? 1 : 0) << (d - 1);
        }
        return conf;
    }

    private static bool PairConflict(byte* c, int n, int p)
    {
        var i = 0;
        if (Avx512BW.IsSupported)
        {
            for (; i + 64 + p <= n; i += 64)
            {
                var a = Vector512.Load(c + i);
                var b = Vector512.Load(c + i + p);
                var bad = ~Vector512.Equals(a, b) & ~Vector512.Equals(a, Vector512<byte>.Zero) & ~Vector512.Equals(b, Vector512<byte>.Zero);
                if (bad != Vector512<byte>.Zero) return true;
            }
        }
        for (; i + p < n; i++)
            if (c[i] != 0 && c[i + p] != 0 && c[i] != c[i + p]) return true;
        return false;
    }

    private static bool FitsExact(byte* c, int n, int p, byte* f)
    {
        Buffer.MemoryCopy(c, f, n, Math.Min(p, n));
        var i = p;
        if (Avx512BW.IsSupported && p >= 64)
        {
            for (; i + 64 <= n; i += 64)
            {
                var cur = Vector512.Load(c + i);
                var prev = Vector512.Load(f + i - p);
                var curZero = Vector512.Equals(cur, Vector512<byte>.Zero);
                var bad = ~Vector512.Equals(cur, prev) & ~curZero & ~Vector512.Equals(prev, Vector512<byte>.Zero);
                if (bad != Vector512<byte>.Zero) return false;
                Vector512.ConditionalSelect(curZero, prev, cur).Store(f + i);
            }
        }
        for (; i < n; i++)
        {
            var prev = f[i - p];
            if (c[i] != 0 && prev != 0 && c[i] != prev) return false;
            f[i] = c[i] != 0 ? c[i] : prev;
        }
        return true;
    }

    /// <summary>Shortest program for the barcode c[0..n).</summary>
    public static int MinPeriod(byte* c, int n)
    {
        var f = GC.AllocateUninitializedArray<byte>(n + 64);
        fixed (byte* fp = f)
        {
            for (var p = 1; p < n; p++)
                if (!PairConflict(c, n, p) && FitsExact(c, n, p, fp)) return p;
        }
        return Math.Max(n, 1);
    }

    public static int MinPeriod(Input input, int line)
    {
        fixed (byte* c = input.Codes) return MinPeriod(c + input.Starts[line], input.Starts[line + 1] - input.Starts[line]);
    }

    /// <summary>Four barcodes per step (AVX2): gather their words with the line starts as indexes, zero the bytes past
    /// each length with a variable shift, compute the conflict bits for d = 1..7 lane-parallel, then look the answers
    /// up in the constant table. Lines longer than 8 symbols use the general routine.</summary>
    public static long Part1(Input input)
    {
        long total = 0;
        var st = input.Starts;
        ref var answers = ref MemoryMarshal.GetArrayDataReference(Answer);
        var l = 0;
        fixed (byte* c = input.Codes)
        fixed (int* sp = st)
        {
            if (Avx2.IsSupported)
            {
                var bias = Vector256.Create(0x7F * Ones);
                var high = Vector256.Create(High);
                var allOnes = Vector256<ulong>.AllBitsSet;
                Span<ulong> conf = stackalloc ulong[4];
                for (; l + 4 <= input.Lines; l += 4)
                {
                    var s0 = Vector128.Load(sp + l);
                    var n32 = Vector128.Load(sp + l + 1) - s0;
                    var n = Avx2.ConvertToVector256Int64(n32).AsUInt64();
                    // all-ones >> (64 - 8n) keeps the low n bytes (counts >= 64 give 0)
                    var keep = Avx2.ShiftRightLogicalVariable(allOnes, Vector256.Create(64UL) - (n << 3));
                    var x = Avx2.GatherVector256((ulong*)c, s0, 1) & keep;
                    var nx = (x + bias) & high;
                    var bits = Vector256<ulong>.Zero;
                    for (var d = 1; d < 8; d++)
                    {
                        var y = x >>> (8 * d);
                        var t = nx & ((y + bias) & high) & (((x ^ y) + bias) & high);
                        bits |= ~Vector256.Equals(t, Vector256<ulong>.Zero) & Vector256.Create(1UL << (d - 1));
                    }
                    bits.Store((ulong*)Unsafe.AsPointer(ref conf[0]));
                    for (var k = 0; k < 4; k++)
                    {
                        var len = sp[l + k + 1] - sp[l + k];
                        total += len <= 8 ? Unsafe.Add(ref answers, len * 128 + (int)conf[k]) : MinPeriod(c + sp[l + k], len);
                    }
                }
            }
            for (; l < input.Lines; l++)
            {
                int start = st[l], n = st[l + 1] - start;
                if (n <= 8)
                {
                    var x = Unsafe.ReadUnaligned<ulong>(c + start);
                    if (n < 8) x &= (1UL << (8 * n)) - 1;
                    total += Unsafe.Add(ref answers, n * 128 + ConflictBits(x));
                }
                else total += MinPeriod(c + start, n);
            }
        }
        return total;
    }

    public static long Part2(Input input)
    {
        fixed (byte* c = input.Codes) return MinPeriod(c, input.Size);
    }
}
