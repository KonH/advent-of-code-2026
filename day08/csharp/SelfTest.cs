namespace AoC2026.Day08;

/// <summary>Puzzle examples, runnable from the AOT binary via --self-test.</summary>
public static class SelfTest
{
    private const string Example = "Seed: abcde\nPassword start: 60\nPassword length: 8\n";

    public static int Run()
    {
        var failures = 0;
        Check("parse", Solution.Parse(Example), new Input("abcde", 60, 8), ref failures);
        Check("step 4 string", Solution.Extend("abcde", 4), "abcdeacbedccaed", ref failures);
        Check("step 11 string", Solution.Extend("abcde", 11),
            "abcdeacbedccaedebcaecdebcaaccdebcdeaccdebbedeaccdeacbedeaccdceacbedeacc", ref failures);
        Check("part1 example", Solution.Part1(Solution.Parse(Example)), "dceacbed", ref failures);
        Check("part2 example", Solution.Part2(Solution.Parse(Example)), "edebcaac", ref failures);
        var built = Solution.Extend("xyzzyq", 200);
        Check("LetterAt matches brute force", Solution.Password("xyzzyq", 1, built.Length), built, ref failures);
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
