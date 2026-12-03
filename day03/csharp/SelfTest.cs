namespace AoC2026.Day03;

/// <summary>Puzzle examples, runnable from the AOT binary via --self-test.</summary>
public static class SelfTest
{
    /// <summary>Small maps from the puzzle statement (rows joined with '/') and their square counts.</summary>
    private static readonly (string Map, long Squares)[] Part1Examples =
    [
        ("#...#/...../...../...../#...#", 1L),
        (".#..#/...../...../.#..#/.....", 1L),
        ("...../...../.##../.##../.....", 1L),
        ("#.###/.##.#/##.##/.#.#./.##.#", 1L),
        ("#..#/.##./.##./#..#", 2L),
        ("#...#/...../..#.#/...../#.#.#", 2L),
        ("#...#../......./..#...#/......./#...#../......./..#...#", 2L),
        (".##../.##.#/...../#.##./..##.", 2L),
        ("#.#.#/...../#.#.#/...../#.#.#", 5L),
        ("#####/#####/#####/#####/#####", 30L),
    ];

    private static readonly (string Map, long Squares)[] Part2Examples =
    [
        ("#...#/...../...../...../#...#", 1L),
        (".#.../....#/...../#..../...#.", 1L),
        ("..#../...../#...#/...../..#..", 1L),
        ("....#../......./#....../......./......#/......./..#....", 1L),
        ("#..#..#/......./......./#..#..#/......./......./#..#..#", 6L),
        ("..#..../....#../.#....#/...#.../#....#./..#..../....#..", 6L),
        ("#.###/.##.#/##.##/.#.#./.##.#", 5L),
        ("#######/#######/#######/#######/#######/#######/#######", 196L),
    ];

    public static int Run()
    {
        var failures = 0;
        foreach (var (map, squares) in Part1Examples)
            Check($"part1 {map}", Solution.Part1(Solution.Parse(map.Replace('/', '\n'))), squares, ref failures);
        foreach (var (map, squares) in Part2Examples)
            Check($"part2 {map}", Solution.Part2(Solution.Parse(map.Replace('/', '\n'))), squares, ref failures);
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
