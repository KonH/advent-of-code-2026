namespace AoC2026.Day04;

public static class Solution
{
    /// <summary>One barcode per line: color letters r/o/y/g/b/v, '?' for an unreadable position.</summary>
    public static string[] Parse(string text) =>
        text.Split('\n', StringSplitOptions.RemoveEmptyEntries | StringSplitOptions.TrimEntries);

    /// <summary>
    /// A printer program of length <paramref name="period"/> reproduces the barcode iff every residue class
    /// i mod period contains at most one distinct known color.
    /// </summary>
    public static bool Fits(ReadOnlySpan<char> code, int period)
    {
        for (var r = 0; r < period; r++)
        {
            var seen = '?';
            for (var i = r; i < code.Length; i += period)
            {
                var c = code[i];
                if (c == '?') continue;
                if (seen == '?') seen = c;
                else if (seen != c) return false;
            }
        }
        return true;
    }

    /// <summary>Shortest program length; the full barcode (period = length) always fits.</summary>
    public static int MinPeriod(ReadOnlySpan<char> code)
    {
        for (var p = 1; p < code.Length; p++)
            if (Fits(code, p)) return p;
        return Math.Max(code.Length, 1);
    }

    public static long Part1(string[] input) => input.Sum(code => (long)MinPeriod(code));

    /// <summary>All lines are one long barcode: same search on the concatenation.</summary>
    public static long Part2(string[] input) => MinPeriod(string.Concat(input));
}
