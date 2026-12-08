namespace AoC2026.Day08;

/// <summary>
/// The seed letters (a view into the input bytes, so parsing allocates nothing) and the password's 1-based start /
/// length.
/// </summary>
public readonly ref struct Input(ReadOnlySpan<byte> seed, long start, int length)
{
    public ReadOnlySpan<byte> Seed { get; } = seed;
    public long Start { get; } = start;
    public int Length { get; } = length;
}

/// <summary>
/// Day 8 (optimized set). The baseline follows the copies back letter by letter (16 letters x 3-6 hops, each with a
/// square root). A run of consecutive positions inside one step's block is a copy of a run of consecutive source
/// positions read backwards, so the whole password range is mapped at once: split it at block boundaries, map each
/// piece to its reversed source range and recurse until the range lies inside a short prefix of the extended string
/// (the seed grown to &lt;= 64 letters on the stack), where it is copied.
/// </summary>
public static class Solution
{
    /// <summary>Lines <c>Seed: abcde</c>, <c>Password start: 60</c>, <c>Password length: 8</c> (any order).</summary>
    public static Input Parse(ReadOnlySpan<byte> data)
    {
        ReadOnlySpan<byte> seed = default;
        long start = 0, length = 0;
        while (!data.IsEmpty)
        {
            var nl = data.IndexOf((byte)'\n');
            var line = nl < 0 ? data : data[..nl];
            data = nl < 0 ? default : data[(nl + 1)..];
            var colon = line.IndexOf((byte)':');
            if (colon < 0) continue;
            var key = line[..colon];
            var value = line[(colon + 1)..].Trim(" \r"u8);
            if (key.SequenceEqual("Seed"u8)) seed = value;
            else if (key.SequenceEqual("Password start"u8)) start = Number(value);
            else if (key.SequenceEqual("Password length"u8)) length = Number(value);
            else throw new FormatException("unknown field");
        }
        if (seed.Length < 2 || start < 1 || length < 0 || length > int.MaxValue) throw new FormatException("bad input");
        return new Input(seed, start, (int)length);
    }

    private static long Number(ReadOnlySpan<byte> v)
    {
        if (v.IsEmpty) throw new FormatException("bad number");
        long n = 0;
        foreach (var c in v)
        {
            if ((uint)(c - '0') > 9) throw new FormatException("bad number");
            n = n * 10 + (c - '0');
        }
        return n;
    }

    public static string Part1(Input input) => Password(input.Seed, input.Start, input.Length);

    /// <summary>Part 2 moves the password start forward by 10^14 letters.</summary>
    public const long Part2Offset = 100_000_000_000_000;

    public static string Part2(Input input) => Password(input.Seed, input.Start + Part2Offset, input.Length);

    private static long Triangle(long k) => k * (k + 1) / 2;

    /// <summary>Smallest k with Triangle(k) ≥ n (n ≥ 1).</summary>
    private static long Step(long n)
    {
        var k = (long)Math.Sqrt(2.0 * n);
        while (Triangle(k) < n) k++;
        while (k > 1 && Triangle(k - 1) >= n) k--;
        return k;
    }

    /// <summary>
    /// Writes the letters of positions p .. p+len-1 to out[at], out[at+dir], ... <paramref name="grown"/> is a prefix
    /// of the extended string (at least the seed); <paramref name="seedLen"/> is the original seed length used by the
    /// block formula.
    /// </summary>
    private static void Fill(ReadOnlySpan<byte> grown, long seedLen, long p, long len, Span<char> output, long at, long dir)
    {
        long size = grown.Length;
        while (len > 0)
        {
            if (p <= size)
            {
                var m = Math.Min(len, size - p + 1);
                for (long i = 0; i < m; i++) output[(int)(at + i * dir)] = (char)grown[(int)(p - 1 + i)];
                p += m; len -= m; at += m * dir;
                continue;
            }
            var a = p - seedLen;                                // a-th appended letter
            var k = Step(a);
            var piece = Math.Min(len, Triangle(k) - a + 1);     // letters left in step k's block
            var src = 2 * k - 1 - (a - Triangle(k - 1) - 1);    // source of the first one; the rest descend
            Fill(grown, seedLen, src - piece + 1, piece, output, at + (piece - 1) * dir, -dir);
            p += piece; len -= piece; at += piece * dir;
        }
    }

    /// <summary>The <paramref name="length"/> letters starting at 1-based <paramref name="start"/>.</summary>
    public static string Password(ReadOnlySpan<byte> seed, long start, int length)
    {
        Span<char> output = length <= 1024 ? stackalloc char[length] : new char[length];
        if (seed.Length > 256)
        {
            Fill(seed, seed.Length, start, length, output, 0, 1);
        }
        else
        {
            // grow the seed by whole steps while it stays <= 64 letters
            Span<byte> pre = stackalloc byte[256];
            seed.CopyTo(pre);
            int size = seed.Length, k = 1;
            for (; size + k <= 64; k++)
            {
                for (var j = 0; j < k; j++) pre[size + j] = pre[2 * k - 2 - j];
                size += k;
            }
            Fill(pre[..size], seed.Length, start, length, output, 0, 1);
        }
        return new string(output);
    }

    /// <summary>The extended string itself after <paramref name="steps"/> steps (brute force, for the self-test).</summary>
    public static string Extend(string seed, int steps)
    {
        var s = new System.Text.StringBuilder(seed);
        for (var n = 1; n <= steps; n++)
            for (var i = 2 * n - 1; i >= n; i--) s.Append(s[i - 1]);
        return s.ToString();
    }
}
