namespace AoC2026.Day08;

/// <summary>The seed letters and the 1-based position / length of the password inside the extended string.</summary>
public sealed record Input(string Seed, long Start, int Length);

public static class Solution
{
    /// <summary>Lines <c>Seed: abcde</c>, <c>Password start: 60</c>, <c>Password length: 8</c> (any order).</summary>
    public static Input Parse(string text)
    {
        var fields = text.Split('\n', StringSplitOptions.RemoveEmptyEntries | StringSplitOptions.TrimEntries)
            .Select(line => line.Split(':', 2, StringSplitOptions.TrimEntries))
            .ToDictionary(kv => kv[0], kv => kv[1]);
        return new Input(fields["Seed"], long.Parse(fields["Password start"]), int.Parse(fields["Password length"]));
    }

    public static string Part1(Input input) => Password(input.Seed, input.Start, input.Length);

    /// <summary>Part 2 moves the password start forward by 10^14 letters.</summary>
    public const long Part2Offset = 100_000_000_000_000;

    public static string Part2(Input input) => Password(input.Seed, input.Start + Part2Offset, input.Length);

    /// <summary>The <paramref name="length"/> letters starting at 1-based <paramref name="start"/>.</summary>
    public static string Password(string seed, long start, int length) =>
        string.Create(length, (seed, start), static (span, s) =>
        {
            for (var i = 0; i < span.Length; i++) span[i] = LetterAt(s.seed, s.start + i);
        });

    /// <summary>Triangular number 1 + 2 + … + k: how many letters steps 1..k have appended.</summary>
    private static long Triangle(long k) => k * (k + 1) / 2;

    /// <summary>
    /// Letter at 1-based <paramref name="position"/> of the extended string, without building it: a letter appended
    /// by step k is a copy of an earlier letter (step k writes positions k..2k−1 in reverse), so follow the copies
    /// back until the position falls inside the seed.
    /// </summary>
    public static char LetterAt(string seed, long position)
    {
        var p = position;
        while (p > seed.Length)
        {
            var n = p - seed.Length;          // index among all appended letters (1-based)
            var k = Step(n);                  // the step that appended it
            var j = n - Triangle(k - 1) - 1;  // offset inside step k's block (0-based)
            p = 2 * k - 1 - j;                // block is positions k..2k−1 reversed
        }
        return seed[(int)p - 1];
    }

    /// <summary>Smallest k with Triangle(k) ≥ n (a floating-point estimate, corrected exactly).</summary>
    private static long Step(long n)
    {
        var k = (long)Math.Sqrt(2.0 * n);
        while (Triangle(k) < n) k++;
        while (k > 1 && Triangle(k - 1) >= n) k--;
        return k;
    }

    /// <summary>The extended string itself after <paramref name="steps"/> steps (used by the self-test as a cross-check).</summary>
    public static string Extend(string seed, int steps)
    {
        var s = new System.Text.StringBuilder(seed);
        for (var n = 1; n <= steps; n++)
            for (var i = 2 * n - 1; i >= n; i--) s.Append(s[i - 1]);
        return s.ToString();
    }
}
