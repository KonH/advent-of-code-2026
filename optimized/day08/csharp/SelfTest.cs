using System.Text;

namespace AoC2026.Day08;

/// <summary>Puzzle examples and brute-force comparisons, runnable from the AOT binary via --self-test.</summary>
public static class SelfTest
{
    private const string Example = "Seed: abcde\nPassword start: 60\nPassword length: 8\n";

    public static int Run()
    {
        var failures = 0;
        var input = Solution.Parse(B(Example));
        Check("parse", (Encoding.ASCII.GetString(input.Seed), input.Start, input.Length), ("abcde", 60L, 8), ref failures);
        Check("step 4 string", Solution.Extend("abcde", 4), "abcdeacbedccaed", ref failures);
        Check("part1 example", Solution.Part1(Solution.Parse(B(Example))), "dceacbed", ref failures);
        Check("part2 example", Solution.Part2(Solution.Parse(B(Example))), "edebcaac", ref failures);
        var built = Solution.Extend("xyzzyq", 200);
        Check("whole string", Solution.Password(B("xyzzyq"), 1, built.Length), built, ref failures);
        var rng = new Random(8);
        string Letters(int n) => string.Create(n, rng, static (s, r) => { for (var i = 0; i < s.Length; i++) s[i] = (char)('a' + r.Next(26)); });
        for (var trial = 0; trial < 300; trial++)
        {
            var seed = Letters(2 + rng.Next(15));
            var full = Solution.Extend(seed, 120);
            var len = rng.Next(200);
            var start = 1 + rng.Next(full.Length - len);
            Check("range vs brute force", Solution.Password(B(seed), start, len), full.Substring(start - 1, len), ref failures);
        }
        var longSeed = Letters(300);
        var longFull = Solution.Extend(longSeed, 60);
        for (var s = 1; s + 40 <= longFull.Length; s += 37)
            Check("long seed", Solution.Password(B(longSeed), s, 40), longFull.Substring(s - 1, 40), ref failures);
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
