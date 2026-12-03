namespace AoC2026.Day02;

/// <summary>Puzzle examples, runnable from the AOT binary via --self-test.</summary>
public static class SelfTest
{
    public static int Run()
    {
        var failures = 0;
        foreach (var (program, want) in new[] { ("obbvb", 16L), ("roygbv", 11L), ("vbgyor", 30L), ("vvvvvv", 35L) })
            Check($"part1 {program}", Solution.Part1(Solution.Parse(program)), want, ref failures);
        foreach (var (program, want) in new[] { ("rybryb", 32L), ("vrvbvg", 33L), ("groovyyoyo", 55L), ("roygbvroygbvroygbv", 103L) })
            Check($"part2 {program}", Solution.Part2(Solution.Parse(program)), want, ref failures);
        Console.WriteLine(failures == 0 ? "self-test: OK" : $"self-test: {failures} failure(s)");
        return failures == 0 ? 0 : 1;
    }

    private static void Check<T>(string name, T actual, T expected, ref int failures)
    {
        if (EqualityComparer<T>.Default.Equals(actual, expected)) return;
        Console.WriteLine($"FAIL {name}: got {actual}, want {expected}");
        failures++;
    }
}
