using System.Text;

namespace AoC2026.Day09;

/// <summary>Puzzle examples, runnable from the AOT binary via --self-test.</summary>
public static class SelfTest
{
    public static int Run()
    {
        var failures = 0;
        Check("part1 Example1", Solution.Part1(Solution.Parse(B("...#..\n......\nF...F.\nL..7..\n......\n...#..\n"))), 290521L, ref failures);
        Check("part2 Example1", Solution.Part2(Solution.Parse(B("...#..\n......\nF...F.\nL..7..\n......\n...#..\n"))), 662985L, ref failures);
        Check("part1 Example2", Solution.Part1(Solution.Parse(B("F-7\n|#|\nL-J\n"))), 50104L, ref failures);
        Check("part2 Example2", Solution.Part2(Solution.Parse(B("F-7\n|#|\nL-J\n"))), 50104L, ref failures);
        Check("part1 Example3", Solution.Part1(Solution.Parse(B("..........\n.|.F..|...\n..|....-..\n...L.F-..J\nL...#...-.\n.....-...|\n..7#L..|..\n|.........\n..||..-.-.\n..........\n"))), 1853455L, ref failures);
        Check("part2 Example3", Solution.Part2(Solution.Parse(B("..........\n.|.F..|...\n..|....-..\n...L.F-..J\nL...#...-.\n.....-...|\n..7#L..|..\n|.........\n..||..-.-.\n..........\n"))), 2663193L, ref failures);
        Check("part2 Example3 CRLF", Solution.Part2(Solution.Parse(B("..........\r\n.|.F..|...\r\n..|....-..\r\n...L.F-..J\r\nL...#...-.\r\n.....-...|\r\n..7#L..|..\r\n|.........\r\n..||..-.-.\r\n..........\r\n"))), 2663193L, ref failures);
        Check("part1 Example2 no final newline", Solution.Part1(Solution.Parse(B("F-7\n|#|\nL-J"))), 50104L, ref failures);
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
