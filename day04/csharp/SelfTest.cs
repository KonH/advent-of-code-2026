namespace AoC2026.Day04;

/// <summary>Puzzle examples, runnable from the AOT binary via --self-test.</summary>
public static class SelfTest
{
    private const string Example = "rgbrgbrgbr\n?rv\no??v???y\n??bg?v??\n??b?????\n???\n";
    private const string Example2 =
        "rro??\n?g\n?g???\n??r?????\n??g?\n??\nyy?v?o\n???v\nb?g??\n?y??v?or\n????r?o\n??\n?????\n?r??v?r\n";

    public static int Run()
    {
        var failures = 0;
        var input = Solution.Parse(Example);
        int[] periods = [3, 2, 5, 4, 1, 1];
        for (var i = 0; i < periods.Length; i++)
            Check($"min period {input[i]}", Solution.MinPeriod(input[i]), periods[i], ref failures);
        Check("part1 example", Solution.Part1(input), 16L, ref failures);
        Check("part2 example", Solution.Part2(Solution.Parse(Example2)), 16L, ref failures);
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
