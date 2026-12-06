namespace AoC2026.Day06;

/// <summary>Puzzle examples, runnable from the AOT binary via --self-test.</summary>
public static class SelfTest
{
    private const string Example = "7-8\n6-9,8\n1-4,6\n5-7,6,2\n9-2,4\n3-1\n8-3\n";

    public static int Run()
    {
        var failures = 0;
        var input = Solution.Parse(Example);
        Check("example lights", input.Ids.Length, 9, ref failures);
        Check("example corners", input.Ids.Count(id => input.Adjacent[id].Count == 2), 4, ref failures);
        Check("part1 example", Solution.Part1(input), 6L, ref failures);
        Anchor[] anchors = [new(1, 11, 20), new(2, 10, 22), new(3, 12, 20)];
        Check("part2 example", Solution.Place(input, anchors, 7), (12L, 22L), ref failures);
        Anchor[] spaced = [new(1, 22, 40), new(2, 20, 44), new(3, 24, 40)];
        Check("part2 example, spacing 2", Solution.Place(input, spaced, 7), (24L, 44L), ref failures);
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
