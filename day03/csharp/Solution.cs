using System.Numerics;

namespace AoC2026.Day03;

/// <summary>Tree map: one bit row per map row (bit c of row r set = tree at column c).</summary>
public sealed record Forest(ulong[][] Rows, int Width);

public static class Solution
{
    public static Forest Parse(string text)
    {
        var lines = text.Split('\n', StringSplitOptions.RemoveEmptyEntries | StringSplitOptions.TrimEntries);
        var width = lines.Max(l => l.Length);
        var rows = lines.Select(line =>
        {
            var row = new ulong[(width + 63) / 64];
            for (var c = 0; c < line.Length; c++)
                if (line[c] == '#') row[c >> 6] |= 1UL << (c & 63);
            return row;
        }).ToArray();
        return new Forest(rows, width);
    }

    /// <summary>
    /// 64 bits of <paramref name="row"/> starting at column 64*w+k (k may be negative), zeros outside the row.
    /// </summary>
    private static ulong Window(ReadOnlySpan<ulong> row, int w, int k)
    {
        var start = 64 * w + k;
        int q = start >> 6, b = start & 63; // arithmetic shift = floor division, so b is in [0, 63]
        var v = Word(row, q) >> b;
        if (b != 0) v |= Word(row, q + 1) << (64 - b);
        return v;

        static ulong Word(ReadOnlySpan<ulong> row, int i) => (uint)i < (uint)row.Length ? row[i] : 0;
    }

    /// <summary>
    /// Squares with corners p, p+(dx,dy), p+(dx−dy,dx+dy), p+(−dy,dx) in (column,row) coordinates, for every tree p.
    /// With dx ≥ 1 and dy ≥ 0 every lattice square has exactly one such edge vector. For a base row r the four corner
    /// rows are fixed, so all columns are tested at once with bit-set ANDs and a popcount.
    /// </summary>
    private static long Squares(Forest forest, int dx, int dy)
    {
        var rows = forest.Rows;
        long n = 0;
        for (var r = 0; r + dx + dy < rows.Length; r++)
        {
            ReadOnlySpan<ulong> a = rows[r], b = rows[r + dy], c = rows[r + dx + dy], d = rows[r + dx];
            for (var w = 0; w < a.Length; w++)
                n += BitOperations.PopCount(a[w] & Window(b, w, dx) & Window(c, w, dx - dy) & Window(d, w, -dy));
        }
        return n;
    }

    /// <summary>Grid-aligned squares: edge vectors (s, 0).</summary>
    public static long Part1(Forest forest) =>
        Enumerable.Range(1, Math.Max(0, Math.Min(forest.Rows.Length, forest.Width) - 1)).Sum(s => Squares(forest, s, 0));

    /// <summary>Squares at any rotation: every edge vector (dx ≥ 1, dy ≥ 0) that fits into the map.</summary>
    public static long Part2(Forest forest)
    {
        var limit = Math.Min(forest.Rows.Length, forest.Width) - 1; // a square spans dx+dy rows and columns
        long total = 0;
        for (var dx = 1; dx <= limit; dx++)
            for (var dy = 0; dx + dy <= limit; dy++)
                total += Squares(forest, dx, dy);
        return total;
    }
}
