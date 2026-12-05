namespace AoC2026.Day05;

/// <summary>Puzzle examples, runnable from the AOT binary via --self-test.</summary>
public static class SelfTest
{
    private const string Example = "[9] [*9] [/2] [1->9] [oct] [bksp]\n";

    public static int Run()
    {
        var failures = 0;
        Check("append to 0", new Button(Op.Append, 3, 10).Press(0), 3L, ref failures);
        Check("append", new Button(Op.Append, 3, 10).Press(3), 33L, ref failures);
        Check("multiply", new Button(Op.Multiply, 11).Press(123), 1353L, ref failures);
        Check("divide", new Button(Op.Divide, 7).Press(118), 16L, ref failures);
        Check("replace", new Button(Op.Replace, From: "1", To: "8").Press(101), 808L, ref failures);
        Check("replace 0", new Button(Op.Replace, From: "0", To: "8").Press(0), 8L, ref failures);
        Check("octal", new Button(Op.Octal).Press(123), 173L, ref failures);
        Check("octal twice", new Button(Op.Octal).Press(173), 255L, ref failures);
        Check("backspace", new Button(Op.Backspace).Press(26), 2L, ref failures);
        var input = Solution.Parse(Example);
        Check("example reachable count", Solution.Reachable(input, 3).Count, 22, ref failures);
        Check("part1 example", Solution.Part1(input), 4268L, ref failures);
        Check("part2 example", Solution.Part2(input), 35332647L, ref failures);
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
