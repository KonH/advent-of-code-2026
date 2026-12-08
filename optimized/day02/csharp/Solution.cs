using System.Numerics;
using System.Runtime.CompilerServices;
using System.Runtime.InteropServices;
using System.Runtime.Intrinsics;
using System.Runtime.Intrinsics.X86;

namespace AoC2026.Day02;

/// <summary>Program as colour indexes 0..5: <c>Codes[0]</c> is a sentinel 0 (the robot starts on red), the program is
/// <c>Codes[1..N]</c>.</summary>
public sealed class Input(byte[] codes, int n)
{
    public readonly byte[] Codes = codes;
    public readonly int N = n;
}

/// <summary>
/// Day 2 (optimized set): letters are mapped to colour indexes 64 at a time with a byte shuffle (AVX-512BW); part 1
/// sums every step cost with vector arithmetic (the previous colour is just the previous byte, so there is no
/// loop-carried dependency); part 2 needs only the six colour counts (vector compare + popcount) followed by at most
/// six greedy moves. Tails shorter than a vector are handled by the scalar code.
/// </summary>
public static class Solution
{
    private const int Colours = 6;
    private const string Palette = "roygbv";

    // (letter >> 1) & 15 is distinct for r o y g b v (9 7 C 3 1 B): one table maps the nibble to the colour, a second
    // maps it back to the letter; a lane is valid iff the round trip reproduces the input byte.
    private static ReadOnlySpan<byte> ToCode => [0xFF, 4, 0xFF, 3, 0xFF, 0xFF, 0xFF, 1, 0xFF, 0, 0xFF, 5, 2, 0xFF, 0xFF, 0xFF];
    private static ReadOnlySpan<byte> ToLetter => [0, (byte)'b', 0, (byte)'g', 0, 0, 0, (byte)'o', 0, (byte)'r', 0, (byte)'v', (byte)'y', 0, 0, 0];

    public static Input Parse(ReadOnlySpan<byte> data)
    {
        var len = data.Length;
        while (len > 0 && data[len - 1] is (byte)'\n' or (byte)'\r' or (byte)' ') len--;
        var codes = GC.AllocateUninitializedArray<byte>(len + 1);
        codes[0] = 0;
        var i = 0;
        if (Avx512BW.IsSupported)
        {
            var toCode = Vector512.Create(Vector128.Create(ToCode));
            var toLetter = Vector512.Create(Vector128.Create(ToLetter));
            var low4 = Vector512.Create((byte)15);
            ref var src = ref MemoryMarshal.GetReference(data);
            for (; i + 64 <= len; i += 64)
            {
                var v = Vector512.LoadUnsafe(ref src, (nuint)i);
                var nib = (v >>> 1) & low4;
                if (Avx512BW.Shuffle(toLetter, nib) != v) return ParseGeneric(data);
                Avx512BW.Shuffle(toCode, nib).StoreUnsafe(ref codes[1 + i]);
            }
        }
        for (; i < len; i++)
        {
            var nib = (data[i] >> 1) & 15;
            if (ToLetter[nib] != data[i]) return ParseGeneric(data);
            codes[1 + i] = ToCode[nib];
        }
        return new Input(codes, len);
    }

    // General layout (whitespace anywhere).
    private static Input ParseGeneric(ReadOnlySpan<byte> data)
    {
        var codes = new List<byte> { 0 };
        foreach (var c in data)
        {
            if (c is (byte)'\n' or (byte)'\r' or (byte)' ') continue;
            var idx = Palette.IndexOf((char)c);
            if (idx < 0) throw new FormatException($"unknown colour {(char)c}");
            codes.Add((byte)idx);
        }
        return new Input([.. codes], codes.Count - 1);
    }

    [MethodImpl(MethodImplOptions.AggressiveInlining)]
    private static int Step(int from, int to)
    {
        var d = to - from;
        return d <= 0 ? d + Colours : d;
    }

    /// <summary>cost = cur − prev, plus 6 when that is ≤ 0; byte lanes summed with SAD into 64-bit lanes.</summary>
    public static long Part1(Input input)
    {
        var codes = input.Codes;
        var n = input.N;
        long total = 0;
        var i = 0;
        if (Avx512BW.IsSupported && n >= 64)
        {
            ref var c = ref MemoryMarshal.GetArrayDataReference(codes);
            var six = Vector512.Create((sbyte)Colours);
            var acc = Vector512<ulong>.Zero;
            for (; i + 64 <= n; i += 64)
            {
                var cur = Vector512.LoadUnsafe(ref c, (nuint)(i + 1)).AsSByte();
                var prev = Vector512.LoadUnsafe(ref c, (nuint)i).AsSByte();
                var d = cur - prev;
                var cost = d + (Vector512.LessThanOrEqual(d, Vector512<sbyte>.Zero) & six);
                acc += Avx512BW.SumAbsoluteDifferences(cost.AsByte(), Vector512<byte>.Zero).AsUInt64();
            }
            total = (long)Vector512.Sum(acc);
        }
        for (; i < n; i++) total += Step(codes[i], codes[i + 1]);
        return total;
    }

    /// <summary>Greedy reordering: standing on colour p the best instruction is p itself (a full lap), so all
    /// remaining p's are consumed at once; then the next best is p−1 (distance 5), p−2 (4), … Only counts matter.</summary>
    public static long Part2(Input input)
    {
        Span<long> counts = stackalloc long[Colours];
        var codes = input.Codes;
        var n = input.N;
        var i = 0;
        if (Avx512BW.IsSupported)
        {
            ref var c = ref MemoryMarshal.GetArrayDataReference(codes);
            for (; i + 64 <= n; i += 64)
            {
                var v = Vector512.LoadUnsafe(ref c, (nuint)(i + 1));
                for (var k = 0; k < Colours; k++)
                    counts[k] += BitOperations.PopCount(Vector512.Equals(v, Vector512.Create((byte)k)).ExtractMostSignificantBits());
            }
        }
        for (; i < n; i++) counts[codes[i + 1]]++;

        long total = 0;
        var pos = 0;
        while (true)
        {
            total += Colours * counts[pos];
            counts[pos] = 0;
            var next = -1;
            for (var k = 1; k < Colours && next < 0; k++)
                if (counts[(pos - k + Colours) % Colours] > 0) next = (pos - k + Colours) % Colours;
            if (next < 0) return total;
            total += Step(pos, next);
            counts[next]--;
            pos = next;
        }
    }
}
