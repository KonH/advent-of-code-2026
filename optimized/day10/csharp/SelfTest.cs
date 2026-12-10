using System.Text;

namespace AoC2026.Day10;

/// <summary>Puzzle examples, runnable from the AOT binary via --self-test.</summary>
public static class SelfTest
{
    public static int Run()
    {
        var failures = 0;
        var regions = Solution.Parse(B(Example));
        Check("region costs", string.Join(",", regions.Select(Solution.RegionCost)), "28,36,48", ref failures);
        Check("part1 example", Solution.Part1(regions), 48384L, ref failures);
        Check("broadcast costs", string.Join(",", regions.Select(Solution.BroadcastCost)), "21,16,34", ref failures);
        Check("part2 example", Solution.Part2(regions), 21L * 16 * 34, ref failures);
        Check("shared maze uses the general path", Solution.Part1(Solution.Parse(B("######\n#@.@S#\n#S####\n######\n"))), 2L, ref failures);
        Console.WriteLine(failures == 0 ? "self-test: OK" : $"self-test: {failures} failure(s)");
        return failures == 0 ? 0 : 1;
    }

    private const string Example = """
        ###################
        #@#...#@....#@....#
        #.#.#.#.###.#.#####
        #...#.#.#.#.#.#...#
        #.#####.#.#.#.#.#.#
        #....S#...#S#...#S#
        ###################

        #########################
        #@..#.#@....#@..#.#@....#
        #.###.#.#####.#.#.#####.#
        #.....#.#...#.#.#.#.#...#
        #####.#.#.###.###.#.#.###
        #....S#....S#....S#....S#
        #########################

        #########################
        #@..#...#@....#.#@......#
        #.#.#.#.#.#####.#.#.#####
        #.#...#.#.#.....#.#.....#
        #.#######.#.###.#.#####.#
        #...#...#.#...#.#.#...#.#
        #.#.#.###.###.#.#.###.#.#
        #.#....S#.....#S#...#..S#
        #########################
        """;

    private static byte[] B(string s) => Encoding.ASCII.GetBytes(s.Replace("\r", ""));

    private static void Check<T>(string name, T actual, T expected, ref int failures)
    {
        if (EqualityComparer<T>.Default.Equals(actual, expected)) return;
        Console.WriteLine($"FAIL {name}: got {actual}, want {expected}");
        failures++;
    }
}
