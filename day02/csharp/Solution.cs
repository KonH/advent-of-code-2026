namespace AoC2026.Day02;

public static class Solution
{
    /// <summary>Repeating order of waypoint colours; red is at index 0.</summary>
    private const string Palette = "roygbv";

    /// <summary>The robot program as colour indexes into <see cref="Palette"/>.</summary>
    public static int[] Parse(string text) =>
        text.Trim()
            .Select(c => Palette.IndexOf(c) is var i and >= 0 ? i : throw new FormatException($"unknown colour '{c}'"))
            .ToArray();

    /// <summary>Distance to the next waypoint of colour <paramref name="to"/> (a full lap if equal).</summary>
    private static int Step(int from, int to)
    {
        var d = (to - from + Palette.Length) % Palette.Length;
        return d == 0 ? Palette.Length : d;
    }

    /// <summary>Total distance travelled starting at a red waypoint.</summary>
    public static long Part1(int[] program)
    {
        long total = 0;
        var pos = 0;
        foreach (var c in program)
        {
            total += Step(pos, c);
            pos = c;
        }
        return total;
    }

    /// <summary>
    /// Greedy reordering: standing on colour p the best instruction is p itself (a full lap), so all remaining
    /// p's are consumed at once; then the next best is p-1 (distance 5), p-2 (4), ... Only counts matter.
    /// </summary>
    public static long Part2(int[] program)
    {
        var n = Palette.Length;
        Span<long> counts = stackalloc long[n];
        foreach (var c in program) counts[c]++;

        long total = 0;
        var pos = 0;
        while (true)
        {
            total += n * counts[pos];
            counts[pos] = 0;
            int? next = null;
            for (var k = 1; k < n && next is null; k++)
                if (counts[(pos - k + n) % n] > 0) next = (pos - k + n) % n;
            if (next is not int c) return total;
            total += Step(pos, c);
            counts[c]--;
            pos = c;
        }
    }
}
