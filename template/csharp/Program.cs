// Advent of Code 2026, day __D__.
//   day__DD__ <input>             print both answers
//   day__DD__ <input> --bench N   also print median in-process timings over N iterations
//   day__DD__ --self-test         run the puzzle examples
using System.Diagnostics;
using AoC2026.Day__DD__;

if (args is ["--self-test"]) return SelfTest.Run();
if (args.Length < 1)
{
    Console.Error.WriteLine("usage: day__DD__ <input> [--bench N] | --self-test");
    return 2;
}

var text = File.ReadAllText(args[0]);
var input = Solution.Parse(text);
Console.WriteLine($"part1: {Solution.Part1(input)}");
Console.WriteLine($"part2: {Solution.Part2(input)}");
if (args is [_, "--bench", var n]) Bench(text, int.Parse(n));
return 0;

static void Bench(string text, int n)
{
    long[] parse = new long[n], p1 = new long[n], p2 = new long[n];
    long sink = 0;
    // Warm-up: the tiered JIT only promotes hot methods to optimised code after a ~100 ms quiet period, so run the
    // whole workload for 600 ms before timing (a no-op for Native AOT, which is already fully optimised).
    for (var warm = Stopwatch.StartNew(); warm.ElapsedMilliseconds < 600;)
    {
        var input = Solution.Parse(text);
        sink ^= Solution.Part1(input);
        sink ^= Solution.Part2(input);
    }
    for (var i = 0; i < n; i++)
    {
        var t0 = Stopwatch.GetTimestamp();
        var input = Solution.Parse(text);
        var t1 = Stopwatch.GetTimestamp();
        sink ^= Solution.Part1(input);
        var t2 = Stopwatch.GetTimestamp();
        sink ^= Solution.Part2(input);
        var t3 = Stopwatch.GetTimestamp();
        (parse[i], p1[i], p2[i]) = (t1 - t0, t2 - t1, t3 - t2);
    }
    Console.WriteLine($"bench iters={n} parse_ns={Median(parse)} part1_ns={Median(p1)} part2_ns={Median(p2)} sink={sink & 1}");
}

static long Median(long[] ticks)
{
    Array.Sort(ticks);
    return (long)(ticks[ticks.Length / 2] * (1_000_000_000.0 / Stopwatch.Frequency));
}
