using System.Text;

namespace AoC2026.Day11;

/// <summary>Puzzle examples, runnable from the AOT binary via --self-test, plus randomised comparisons with
/// brute force.</summary>
public static class SelfTest
{
    public static int Run()
    {
        var failures = 0;
        Check("acc + -3 from 11", Solution.Run(Solution.Parse(B("acc = acc + -3")), 11), 8L, ref failures);
        Check("93 - acc from 8", Solution.Run(Solution.Parse(B("acc = 93 - acc")), 8), 85L, ref failures);
        Check("condition true", Solution.Run(Solution.Parse(B("acc = acc + 10 if acc < 100")), 90), 100L, ref failures);
        Check("condition false", Solution.Run(Solution.Parse(B("acc = acc + 10 if acc < 100")), 100), 100L, ref failures);
        Check("part1 example", Solution.Part1(Solution.Parse(B(Example))), 3545L, ref failures);
        Check("part2 example", Solution.Part2(Solution.Parse(B(Example))), 40L, ref failures);
        var listed = string.Join(", ", Solution.Preimages(Solution.Parse(B(Example)), 2026)
            .SelectMany(iv => Enumerable.Range(0, (int)(iv.Hi - iv.Lo + 1)).Select(k => iv.Lo + k)));
        Check("part2 example locations", listed, Listed, ref failures);
        long brute = 0;
        var ex = Solution.Parse(B(Example));
        for (long a = -100_000; a <= 100_000; a++) brute += Solution.Run(ex, a) == 2026 ? 1 : 0;
        Check("part2 example brute force", brute, 40L, ref failures);

        var rng = new Random(12345);
        for (var t = 0; t < 300; t++)
        {
            long[] scales = [3, 7, 40, 3000];
            long scale = scales[rng.Next(4)];
            long R() => rng.NextInt64(-scale, scale + 1);
            var sb = new StringBuilder();
            int n = 1 + rng.Next(14);
            for (int i = 0; i < n; i++)
            {
                sb.Append(rng.Next(2) == 0 ? $"acc = acc + {R()}" : $"acc = {R()} - acc");
                if (rng.Next(3) != 0) sb.Append($" if acc {(rng.Next(2) == 0 ? "<" : ">")} {R()}");
                sb.Append('\n');
            }
            var input = Solution.Parse(B(sb.ToString()));
            long want = 0;
            for (long a = -200_000; a <= 200_000; a++) want += Solution.Run(input, a) == 2026 ? 1 : 0;
            long got = Solution.Part2(input);
            bool ok = input.Ok && got == want;
            foreach (var iv in Solution.Preimages(input, 2026))
                ok &= Solution.Run(input, iv.Lo - 1) != 2026 && Solution.Run(input, iv.Hi + 1) != 2026;
            if (!ok)
            {
                Console.WriteLine($"FAIL random program {t}: got {got}, brute force {want}\n{sb}");
                failures++;
                break;
            }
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

    public const string Listed =
        "412, 415, 416, 421, 422, 423, 424, 429, 430, 433, 438, 441, 442, 447, " +
        "448, 449, 450, 455, 456, 459, 460, 463, 464, 469, 470, 471, 472, 477, " +
        "478, 481, 486, 489, 490, 495, 496, 497, 498, 503, 504, 507";
}
