namespace AoC2026.Day09;

/// <summary>Puzzle examples, runnable from the AOT binary via --self-test.</summary>
public static class SelfTest
{
    private const string Example1 = "...#..\n......\nF...F.\nL..7..\n......\n...#..\n";
    private const string Example2 = "F-7\n|#|\nL-J\n";
    private const string Example3 = "..........\n.|.F..|...\n..|....-..\n...L.F-..J\nL...#...-.\n.....-...|\n..7#L..|..\n|.........\n..||..-.-.\n..........\n";

    public static int Run()
    {
        var failures = 0;
        Check("part1 Example1", Solution.Part1(Solution.Parse(Example1)), 290521L, ref failures);
        Check("part2 Example1", Solution.Part2(Solution.Parse(Example1)), 662985L, ref failures);
        Check("part1 Example2", Solution.Part1(Solution.Parse(Example2)), 50104L, ref failures);
        Check("part2 Example2", Solution.Part2(Solution.Parse(Example2)), 50104L, ref failures);
        Check("part1 Example3", Solution.Part1(Solution.Parse(Example3)), 1853455L, ref failures);
        Check("part2 Example3", Solution.Part2(Solution.Parse(Example3)), 2663193L, ref failures);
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
