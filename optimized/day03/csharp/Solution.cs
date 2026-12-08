using System.Numerics;
using System.Runtime.CompilerServices;
using System.Runtime.Intrinsics;
using System.Runtime.Intrinsics.X86;

namespace AoC2026.Day03;

/// <summary>Bit sets of the map, each a zero-padded run of <see cref="Solution.Stride"/> bytes so that any 64-bit
/// window can be read with one unaligned load.</summary>
public sealed class Input
{
    public int Width, Height;
    public byte[] Rows = [];   // Rows[r]: bit c = tree at (c, r)
    public byte[] Cols = [];   // Cols[c]: bit r = tree at (c, r)
    public byte[] Diags = [];  // Diags[c - r + Height - 1]: bit r = tree at (c, r)
    public ushort[] Trees = []; // (r << 8) | c
}

/// <summary>
/// Day 3 (optimized set): fix one corner on a tree instead of sweeping every edge vector over every row.
/// With corner p = (x, y) and edge vector (dx, dy), dx ≥ 1, dy ≥ 0, the other corners are
/// q = (x+dx, y+dy) on row y+dy, c3 = (x+dx−dy, y+dx+dy) on diagonal col−row = x−y−2dy (independent of dx) and
/// c4 = (x−dy, y+dx) on column x−dy; so for a fixed tree and dy all dx are tested at once by ANDing the row, column
/// and diagonal bit windows that start just after the tree and counting the bits.
/// </summary>
public static unsafe class Solution
{
    public const int MaxSide = 255;
    public const int Stride = 80;

    public static Input Parse(ReadOnlySpan<byte> data)
    {
        // line extents (CR/LF tolerant)
        Span<int> starts = stackalloc int[MaxSide + 1], lens = stackalloc int[MaxSide + 1];
        int h = 0, w = 0;
        for (var pos = 0; pos < data.Length;)
        {
            var nl = data[pos..].IndexOf((byte)'\n');
            var end = nl < 0 ? data.Length : pos + nl;
            var len = end - pos;
            if (len > 0 && data[end - 1] == '\r') len--;
            if (len > 0)
            {
                if (h == MaxSide || len > MaxSide) throw new FormatException("map larger than MaxSide");
                starts[h] = pos;
                lens[h++] = len;
                w = Math.Max(w, len);
            }
            pos = end + 1;
        }
        var input = new Input
        {
            Width = w, Height = h,
            Rows = new byte[h * Stride], Cols = new byte[w * Stride], Diags = new byte[(w + h) * Stride],
        };
        var trees = GC.AllocateUninitializedArray<ushort>(w * h);
        var nt = 0;
        var hash = Vector512.Create((byte)'#');
        fixed (byte* s = data)
        fixed (byte* rows = input.Rows, cols = input.Cols, diags = input.Diags)
        {
            for (var r = 0; r < h; r++)
            {
                for (var c0 = 0; c0 < lens[r]; c0 += 64)
                {
                    var n = Math.Min(64, lens[r] - c0);
                    ulong m;
                    if (n == 64 || starts[r] + c0 + 64 <= data.Length) // full 64-byte load stays inside the input
                    {
                        m = Vector512.Equals(Vector512.Load(s + starts[r] + c0), hash).ExtractMostSignificantBits();
                        if (n < 64) m &= (1UL << n) - 1;
                    }
                    else
                    {
                        m = 0;
                        for (var k = 0; k < n; k++) if (s[starts[r] + c0 + k] == '#') m |= 1UL << k;
                    }
                    Unsafe.WriteUnaligned(rows + r * Stride + c0 / 8, m);
                    for (; m != 0; m &= m - 1)
                    {
                        var c = c0 + BitOperations.TrailingZeroCount(m);
                        trees[nt++] = (ushort)(r << 8 | c);
                        cols[c * Stride + (r >> 3)] |= (byte)(1 << (r & 7));
                        diags[(c - r + h - 1) * Stride + (r >> 3)] |= (byte)(1 << (r & 7));
                    }
                }
            }
        }
        input.Trees = trees[..nt];
        return input;
    }

    [MethodImpl(MethodImplOptions.AggressiveInlining)]
    private static ulong Window(byte* set, int bit) => Unsafe.ReadUnaligned<ulong>(set + (bit >> 3)) >> (bit & 7);

    [MethodImpl(MethodImplOptions.AggressiveInlining)]
    private static ulong Low(ulong m, int n) => Bmi2.X64.IsSupported ? Bmi2.X64.ZeroHighBits(m, (ulong)n) : n >= 64 ? m : m & ((1UL << n) - 1);

    /// <summary>Number of dx in [1, len] whose three remaining corners are trees. Two 56-bit chunks are always
    /// evaluated (the second masked to zero width when len ≤ 56), so the hot loop has no data-dependent branch.</summary>
    [MethodImpl(MethodImplOptions.AggressiveInlining)]
    private static int CountRun(byte* a, int sa, byte* b, int sb, byte* c, int sc, int len)
    {
        var m0 = Window(a, sa) & Window(b, sb) & Window(c, sc);
        var m1 = Window(a, sa + 56) & Window(b, sb + 56) & Window(c, sc + 56);
        var n = BitOperations.PopCount(Low(m0, Math.Min(56, len))) + BitOperations.PopCount(Low(m1, Math.Clamp(len - 56, 0, 56)));
        for (var k = 112; k < len; k += 56)
            n += BitOperations.PopCount(Low(Window(a, sa + k) & Window(b, sb + k) & Window(c, sc + k), Math.Min(56, len - k)));
        return n;
    }

    /// <summary>Grid-aligned squares: dy = 0.</summary>
    public static long Part1(Input f)
    {
        long total = 0;
        fixed (byte* rows = f.Rows, cols = f.Cols, diags = f.Diags)
        {
            foreach (var t in f.Trees)
            {
                int x = t & 0xFF, y = t >> 8;
                var len = Math.Min(f.Width - 1 - x, f.Height - 1 - y);
                if (len <= 0) continue;
                total += CountRun(rows + y * Stride, x + 1, cols + x * Stride, y + 1, diags + (x - y + f.Height - 1) * Stride, y + 1, len);
            }
        }
        return total;
    }

    /// <summary>Squares at any rotation: every tree as the corner whose outgoing edge vector has dx ≥ 1, dy ≥ 0.</summary>
    public static long Part2(Input f)
    {
        long total = 0;
        int w = f.Width, h = f.Height;
        fixed (byte* rows = f.Rows, cols = f.Cols, diags = f.Diags)
        {
            foreach (var t in f.Trees)
            {
                int x = t & 0xFF, y = t >> 8;
                if (x >= w - 1) continue;
                var dyMax = Math.Min(Math.Min(x, h - 2 - y), (x - y + h - 1) / 2);
                var row = rows + y * Stride;
                var col = cols + x * Stride;
                var diag = diags + (x - y + h - 1) * Stride;
                for (var dy = 0; dy <= dyMax; dy++, row += Stride, col -= Stride, diag -= 2 * Stride)
                    total += CountRun(row, x + 1, col, y + 1, diag, y + dy + 1, Math.Min(w - 1 - x, h - 1 - y - dy));
            }
        }
        return total;
    }
}
