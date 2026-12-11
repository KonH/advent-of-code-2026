namespace AoC2026.Day11;

/// <summary>Puzzle examples, runnable from the AOT binary via --self-test.</summary>
public static class SelfTest
{
    public static int Run()
    {
        var failures = 0;
        Check("acc + -3 from 11", Solution.Run(Solution.Parse("acc = acc + -3"), 11), 8L, ref failures);
        Check("93 - acc from 8", Solution.Run(Solution.Parse("acc = 93 - acc"), 8), 85L, ref failures);
        Check("condition true", Solution.Run(Solution.Parse("acc = acc + 10 if acc < 100"), 90), 100L, ref failures);
        Check("condition false", Solution.Run(Solution.Parse("acc = acc + 10 if acc < 100"), 100), 100L, ref failures);
        Check("part1 example", Solution.Part1(Solution.Parse(Example)), 3545L, ref failures);
        Check("part2 example", Solution.Part2(Solution.Parse(Example)), 40L, ref failures);
        var listed = string.Join(", ", Solution.Preimages(Solution.Parse(Example), 2026)
            .SelectMany(iv => Enumerable.Range(0, (int)(iv.Hi - iv.Lo + 1)).Select(k => iv.Lo + k)));
        Check("part2 example locations", listed, Listed, ref failures);
        Console.WriteLine(failures == 0 ? "self-test: OK" : $"self-test: {failures} failure(s)");
        return failures == 0 ? 0 : 1;
    }

    public const string Example = """
        acc = acc + 48 if acc < 460
        acc = 1538 - acc
        acc = 2109 - acc if acc > 1055
        acc = acc + 513
        acc = acc + -8 if acc > 1554
        acc = 3937 - acc
        acc = 4773 - acc if acc > 2385
        acc = acc + 1 if acc > 2380
        acc = 4765 - acc if acc < 2382
        acc = acc + -1 if acc < 2384
        acc = 4769 - acc if acc < 2385
        acc = acc + -359
        """;

    private const string Listed =
        "412, 415, 416, 421, 422, 423, 424, 429, 430, 433, 438, 441, 442, 447, " +
        "448, 449, 450, 455, 456, 459, 460, 463, 464, 469, 470, 471, 472, 477, " +
        "478, 481, 486, 489, 490, 495, 496, 497, 498, 503, 504, 507";

    private static void Check<T>(string name, T actual, T expected, ref int failures)
    {
        if (EqualityComparer<T>.Default.Equals(actual, expected)) return;
        Console.WriteLine($"FAIL {name}: got {actual}, want {expected}");
        failures++;
    }
}
