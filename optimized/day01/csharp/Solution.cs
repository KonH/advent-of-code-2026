using System.Runtime.CompilerServices;
using System.Runtime.InteropServices;
using System.Runtime.Intrinsics;
using System.Runtime.Intrinsics.X86;

namespace AoC2026.Day01;

/// <summary>
/// Day 1 (optimized set): parsing and counting are fused into one pass that fills a dense histogram
/// (<c>counts[id]</c>); the three most / least frequent IDs are found with a vectorised scan that only does scalar
/// work when a count can enter the current top three.
/// </summary>
public static class Solution
{
    /// <summary>Dense histogram, length a multiple of 16 (zero-padded).</summary>
    public static uint[] Parse(ReadOnlySpan<byte> data)
    {
        var counts = new uint[1024];
        if (!ParseFixed3(data, counts))
        {
            Array.Clear(counts);
            counts = ParseGeneric(data, counts);
        }
        return counts;
    }

    // General parser: whitespace-separated non-negative integers of any width.
    private static uint[] ParseGeneric(ReadOnlySpan<byte> s, uint[] counts)
    {
        for (var i = 0; i < s.Length;)
        {
            var d = (uint)(s[i] - '0');
            if (d > 9)
            {
                if (s[i] is not ((byte)' ' or (byte)'\n' or (byte)'\r' or (byte)'\t'))
                    throw new FormatException($"unexpected byte {s[i]}");
                i++;
                continue;
            }
            var v = 0;
            while (d <= 9)
            {
                v = v * 10 + (int)d;
                d = ++i < s.Length ? (uint)(s[i] - '0') : 255u;
            }
            if (v >= counts.Length) Array.Resize(ref counts, Math.Max((v | 15) + 1, 2 * counts.Length));
            counts[v]++;
        }
        return counts;
    }

    // Fast path for the real format: 4-byte records "ddd\n", 8 records per AVX2 step.
    private static unsafe bool ParseFixed3(ReadOnlySpan<byte> s, uint[] counts)
    {
        if (s.Length % 4 != 0) return false;
        var i = 0;
        fixed (byte* p = s)
        fixed (uint* c = counts)
        {
            if (Avx2.IsSupported)
            {
                var zero = Vector256.Create((byte)'0');
                var nlPos = Vector256.Create(0xFF000000u).AsByte();
                var expect = Vector256.Create(0x0A000000u).AsByte();
                var nine = Vector256.Create((byte)9);
                var weights = Vector256.Create(0x00010A64).AsSByte(); // 100, 10, 1, 0
                var ones = Vector256.Create((short)1);
                var buf = stackalloc uint[8];
                for (; i + 32 <= s.Length; i += 32)
                {
                    var v = Avx.LoadVector256(p + i);
                    var digits = Avx2.AndNot(nlPos, Avx2.Subtract(v, zero));
                    var bad = Avx2.Or(Avx2.Xor(Avx2.And(v, nlPos), expect), Avx2.SubtractSaturate(digits, nine));
                    if (!Avx.TestZ(bad, bad)) return false;
                    var vals = Avx2.MultiplyAddAdjacent(Avx2.MultiplyAddAdjacent(digits, weights), ones).AsUInt32();
                    vals.Store(buf);
                    c[buf[0]]++; c[buf[1]]++; c[buf[2]]++; c[buf[3]]++; c[buf[4]]++; c[buf[5]]++; c[buf[6]]++; c[buf[7]]++;
                }
            }
            for (; i < s.Length; i += 4)
            {
                uint a = (uint)(p[i] - '0'), b = (uint)(p[i + 1] - '0'), d = (uint)(p[i + 2] - '0');
                if (p[i + 3] != '\n' || a > 9 || b > 9 || d > 9) return false;
                c[a * 100 + b * 10 + d]++;
            }
        }
        return true;
    }

    /// <summary>The three IDs that occur most often (ties: smaller ID first).</summary>
    public static long Part1(uint[] counts) => Top3(counts, 0u, mostCommon: true);

    /// <summary>The three IDs (that occur at all) that occur least often (ties: smaller ID first).</summary>
    public static long Part2(uint[] counts) => Top3(counts, uint.MaxValue, mostCommon: false);

    // Scanning IDs in increasing order, a later ID enters the top three only if it is strictly better than the third
    // (ties keep the smaller ID). Whole 16-count chunks are tested with one vector compare.
    // Least common: 0 < x < t  <=>  x - 1 < t - 1 (unsigned wrap-around turns count 0 into the largest value).
    private static long Top3(uint[] counts, uint init, bool mostCommon)
    {
        Span<uint> cnt = [init, init, init];
        Span<int> id = [0, 0, 0];
        var vecs = MemoryMarshal.Cast<uint, Vector512<uint>>(counts.AsSpan());
        var one = Vector512.Create(1u);
        for (var ci = 0; ci < vecs.Length; ci++)
        {
            var v = mostCommon ? vecs[ci] : vecs[ci] - one;
            var t = Vector512.Create(mostCommon ? cnt[2] : cnt[2] - 1);
            if (!Vector512.GreaterThanAny(mostCommon ? v : t, mostCommon ? t : v)) continue;
            for (var k = 0; k < 16; k++)
            {
                var i = ci * 16 + k;
                var x = counts[i];
                if (!Better(x, cnt[2], mostCommon)) continue;
                if (Better(x, cnt[0], mostCommon)) { (cnt[2], cnt[1], cnt[0]) = (cnt[1], cnt[0], x); (id[2], id[1], id[0]) = (id[1], id[0], i); }
                else if (Better(x, cnt[1], mostCommon)) { (cnt[2], cnt[1]) = (cnt[1], x); (id[2], id[1]) = (id[1], i); }
                else { cnt[2] = x; id[2] = i; }
            }
        }
        return (long)id[0] * id[1] * id[2];
    }

    [MethodImpl(MethodImplOptions.AggressiveInlining)]
    private static bool Better(uint x, uint t, bool mostCommon) => mostCommon ? x > t : x - 1 < t - 1;
}
