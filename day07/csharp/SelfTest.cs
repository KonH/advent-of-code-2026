namespace AoC2026.Day07;

/// <summary>Puzzle examples, runnable from the AOT binary via --self-test.</summary>
public static class SelfTest
{
    public const string Example = """
        A is at 10606,13707
        B is +17,-161 from A
        C is -91,+60 from D
        E is at 10379,13888
        G is +0,-0 from H
        SHOVEL is between F and C
        F is at 9960,13817
        D is between E and B
        """;

    /// <summary>Not from the statement: X needs reasoning "backwards" – M is known, so its two halves P and Q (whose
    /// difference is known) can be located, and X hangs off Q. The forward-only resolver of part 1 cannot do this.</summary>
    public const string Backwards = """
        M is between P and Q
        P is +2,+0 from Q
        M is at 5,5
        X is -1,+3 from Q
        Z is between X and UNKNOWN
        """;

    public static int Run()
    {
        var failures = 0;
        var input = Solution.Parse(Example);
        var pos = Solution.Resolve(input);
        Check("example B", pos[input.Ids["B"]], new Point(10623, 13546), ref failures);
        Check("example D", pos[input.Ids["D"]], new Point(10501, 13717), ref failures);
        Check("example C", pos[input.Ids["C"]], new Point(10410, 13777), ref failures);
        Check("example G (unknown H)", pos[input.Ids["G"]], null, ref failures);
        Check("part1 example", Solution.Part1(input), "10185,13797", ref failures);
        var solved = Solution.SolveAll(input);
        for (var id = 0; id < input.Count; id++)
            Check($"solver agrees with resolver ({id})", solved.TryGetValue(id, out var s) ? new Point(s.X.Num, s.Y.Num) : (Point?)null, pos[id], ref failures);
        var back = Solution.Parse(Backwards);
        Check("forward resolver cannot place X", Solution.Resolve(back)[back.Ids["X"]], null, ref failures);
        Check("part2 backwards example", Solution.Part2(back), "3,8", ref failures);
        Check("Z stays unknown", Solution.SolveAll(back).ContainsKey(back.Ids["Z"]), false, ref failures);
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
