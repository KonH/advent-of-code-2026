using System.Text;

namespace AoC2026.Day02;

/// <summary>Puzzle examples, runnable from the AOT binary via --self-test.</summary>
public static class SelfTest
{
    public static int Run()
    {
        var failures = 0;
        foreach (var (p, want) in new[] { ("obbvb", 16L), ("roygbv", 11L), ("vbgyor", 30L), ("vvvvvv", 35L), ("obbvb\n", 16L), ("ob b\nvb", 16L) })
            Check($"part1 {p}", Solution.Part1(Solution.Parse(B(p))), want, ref failures);
        foreach (var (p, want) in new[] { ("rybryb", 32L), ("vrvbvg", 33L), ("groovyyoyo", 55L), ("roygbvroygbvroygbv", 103L) })
            Check($"part2 {p}", Solution.Part2(Solution.Parse(B(p))), want, ref failures);
        // long program (several 64-byte vectors + tail) against a scalar reference
        var codes = Enumerable.Range(0, 1000).Select(i => (i * 7 + i / 3) % 6).ToArray();
        long want1 = 0;
        for (int i = 0, prev = 0; i < codes.Length; prev = codes[i++]) want1 += (codes[i] - prev + 6) % 6 is 0 ? 6 : (codes[i] - prev + 6) % 6;
        Check("long program", Solution.Part1(Solution.Parse(B(string.Concat(codes.Select(c => "roygbv"[c])) + "\n"))), want1, ref failures);
        var counts = new long[6];
        foreach (var c in codes) counts[c]++;
        Check("long program part2 vs counts", Solution.Part2(Solution.Parse(B(string.Concat(codes.Select(c => "roygbv"[c]))))),
            Solution.Part2(Solution.Parse(B(string.Concat(codes.Select(c => "roygbv"[c] + " "))))), ref failures);
        Console.WriteLine(failures == 0 ? "self-test: OK" : $"self-test: {failures} failure(s)");
        return failures == 0 ? 0 : 1;
    }

    private static byte[] B(string s) => Encoding.ASCII.GetBytes(s);

    private static void Check<T>(string name, T actual, T expected, ref int failures)
    {
        if (EqualityComparer<T>.Default.Equals(actual, expected)) return;
        Console.WriteLine($"FAIL {name}: got {actual}, want {expected}");
        failures++;
    }
}
