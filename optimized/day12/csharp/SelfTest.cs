using System.Text;

namespace AoC2026.Day12;

/// <summary>Puzzle examples, runnable from the AOT binary via --self-test, plus random workshops compared against the
/// baseline algorithm (Solution.SolveReference).</summary>
public static class SelfTest
{
    public static int Run()
    {
        var failures = 0;
        var rooms = Solution.Parse(B(Example));
        Check("no expansion (25x25)", Solution.Solve(rooms, 0), 40L, ref failures);
        // 125x125, 625x625, 3125x3125: values checked by a plain BFS in the baseline Go tests
        Check("1 expansion", Solution.Solve(rooms, 1), 222L, ref failures);
        Check("2 expansions", Solution.Solve(rooms, 2), 1168L, ref failures);
        Check("3 expansions", Solution.Solve(rooms, 3), 6006L, ref failures);
        Check("part1 example", Solution.Part1(rooms), 19472200L, ref failures);
        Check("reference part1 example", Solution.SolveReference(rooms, Solution.Expansions), 19472200L, ref failures);
        var rng = new Random(12);
        const string alphabet = "TabcdefgXYZ";
        for (var trial = 0; trial < 300; trial++)
        {
            int rc = 1 + trial % 5, n = 3 + 2 * (trial % 4), m = n / 2;
            var p = 0.45 + 0.08 * (trial % 7);
            var sb = new StringBuilder();
            for (var r = 0; r < rc; r++)
            {
                sb.Append("Room \"").Append(alphabet[r]).Append("\":\n\n");
                for (var i = 0; i < n; i++)
                {
                    for (var j = 0; j < n; j++) sb.Append(alphabet[rng.Next(rc)]);
                    sb.Append('\n');
                }
                sb.Append('\n');
                for (var i = 0; i < n; i++)
                {
                    for (var j = 0; j < n; j++)
                    {
                        var border = i == 0 || i == n - 1 || j == 0 || j == n - 1;
                        var door = (i == 0 || i == n - 1) ? j == m : (j == 0 || j == n - 1) && i == m;
                        sb.Append(door || (!border && rng.NextDouble() < p) ? '.' : '#');
                    }
                    sb.Append('\n');
                }
                sb.Append("\n\n");
            }
            var input = Solution.Parse(B(sb.ToString()));
            var maxLevel = n <= 5 ? 8 : 4;
            for (var k = 0; k <= maxLevel; k++)
                Check($"random trial {trial} level {k}", Solution.Solve(input, k), Solution.SolveReference(input, k), ref failures);
        }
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

}
