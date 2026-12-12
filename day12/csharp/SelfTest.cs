namespace AoC2026.Day12;

/// <summary>Puzzle examples, runnable from the AOT binary via --self-test.</summary>
public static class SelfTest
{
    public static int Run()
    {
        var failures = 0;
        var rooms = Solution.Parse(Example);
        Check("T mundane left -> right", Solution.MundaneDistances(rooms['T'].Walls)[(int)Side.Left, (int)Side.Right], 6L, ref failures);
        Check("no expansion (25x25)", Solution.Solve(rooms, 0), 40L, ref failures);
        // 125x125, 625x625, 3125x3125: values checked by a plain BFS in the Go tests
        Check("1 expansion", Solution.Solve(rooms, 1), 222L, ref failures);
        Check("2 expansions", Solution.Solve(rooms, 2), 1168L, ref failures);
        Check("3 expansions", Solution.Solve(rooms, 3), 6006L, ref failures);
        Check("part1 example", Solution.Part1(rooms), 19472200L, ref failures);
        Console.WriteLine(failures == 0 ? "self-test: OK" : $"self-test: {failures} failure(s)");
        return failures == 0 ? 0 : 1;
    }

    public const string Example = """
        Room "T":

        92tt9
        2929t
        TTt2T
        ttt29
        99t9t

        ##.##
        ##..#
        ..#..
        #...#
        ##.##


        Room "t":

        t9tt9
        9t2tt
        t9t9t
        tt22t
        9tt29

        ##.##
        ##..#
        ..#..
        #..##
        ##.##


        Room "9":

        92229
        ttt9t
        t2ttt
        t9t29
        9tt9t

        ##.##
        ###.#
        ..#..
        #.###
        ##.##


        Room "2":

        92299
        222t2
        222t2
        9t222
        29229

        ##.##
        #..##
        ..#..
        ##..#
        ##.##
        """;

    private static void Check<T>(string name, T actual, T expected, ref int failures)
    {
        if (EqualityComparer<T>.Default.Equals(actual, expected)) return;
        Console.WriteLine($"FAIL {name}: got {actual}, want {expected}");
        failures++;
    }
}
