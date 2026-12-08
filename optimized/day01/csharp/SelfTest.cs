using System.Text;

namespace AoC2026.Day01;

/// <summary>Puzzle examples, runnable from the AOT binary via --self-test.</summary>
public static class SelfTest
{
    public static int Run()
    {
        var failures = 0;
        const string example = "57\n57\n55\n57\n76\n78\n57\n45\n43\n78\n43\n76\n43\n78\n57\n45\n57\n76\n43\n43\n76\n";
        Check("part1 example", Solution.Part1(Solution.Parse(B(example))), 186276L, ref failures);
        Check("part2 example", Solution.Part2(Solution.Parse(B(example))), 193050L, ref failures);
        Check("part1 one line", Solution.Part1(Solution.Parse(B(example.Replace('\n', ' ')))), 186276L, ref failures);
        Check("part2 large ids", Solution.Part2(Solution.Parse(B("5000 5000 70000 70000 70000 3 3 3 3 9 9"))), 9L * 5000 * 70000, ref failures);
        // fixed-width fast path (more than 32 bytes) against the generic parser
        var lines = string.Concat(Enumerable.Range(0, 300).Select(i => $"{100 + i * 37 % 900}\n"));
        Check("fast path", Solution.Part1(Solution.Parse(B(lines))), Solution.Part1(Solution.Parse(B(lines.Replace('\n', ' ')))), ref failures);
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
}
