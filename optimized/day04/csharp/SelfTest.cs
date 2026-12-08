namespace AoC2026.Day04;

/// <summary>Puzzle examples, runnable from the AOT binary via --self-test.</summary>
public static class SelfTest
{
    private const string Example = "rgbrgbrgbr\n?rv\no??v???y\n??bg?v??\n??b?????\n???\n";
    private const string Example2 =
        "rro??\n?g\n?g???\n??r?????\n??g?\n??\nyy?v?o\n???v\nb?g??\n?y??v?or\n????r?o\n??\n?????\n?r??v?r\n";

    public static int Run()
    {
        var failures = 0;
        var input = Solution.Parse(B(Example));
        int[] periods = [3, 2, 5, 4, 1, 1];
        for (var i = 0; i < periods.Length; i++)
            Check($"min period line {i}", Solution.MinPeriod(input, i), periods[i], ref failures);
        Check("part1 example", Solution.Part1(input), 16L, ref failures);
        Check("part2 example", Solution.Part2(Solution.Parse(B(Example2))), 16L, ref failures);
        Check("hidden conflict", Solution.Part1(Solution.Parse(B("r?b\n"))), 3L, ref failures);
        // random periodic barcodes against a brute-force reference (part 2 style long ones, part 1 style short ones)
        var rnd = new Random(12345);
        var many = new System.Text.StringBuilder();
        long manyWant = 0;
        for (var t = 0; t < 600; t++)
        {
            var shortLine = t >= 300;
            int n = shortLine ? 1 + rnd.Next(12) : 1 + rnd.Next(400), period = 1 + rnd.Next(shortLine ? 6 : 150);
            var basis = Enumerable.Range(0, period).Select(_ => "roygbv"[rnd.Next(6)]).ToArray();
            var text = new string(Enumerable.Range(0, n).Select(k => rnd.Next(100) < (shortLine ? 50 : 80) ? '?' : rnd.Next(100) < 2 ? "roygbv"[rnd.Next(6)] : basis[k % period]).ToArray());
            var want = Math.Max(n, 1);
            for (var p = 1; p < n; p++)
            {
                var ok = true;
                for (var a = 0; a < n && ok; a++)
                    for (var b = a + p; b < n && ok; b += p) ok = text[a] == '?' || text[b] == '?' || text[a] == text[b];
                if (ok) { want = p; break; }
            }
            if (shortLine) { many.Append(text).Append('\n'); manyWant += want; }
            else Check($"random {text}", Solution.Part2(Solution.Parse(B(text + "\n"))), (long)want, ref failures);
        }
        Check("random short lines", Solution.Part1(Solution.Parse(B(many.ToString()))), manyWant, ref failures);
        Console.WriteLine(failures == 0 ? "self-test: OK" : $"self-test: {failures} failure(s)");
        return failures == 0 ? 0 : 1;
    }

    private static byte[] B(string s) => System.Text.Encoding.ASCII.GetBytes(s);

    private static void Check<T>(string name, T actual, T expected, ref int failures)
    {
        if (EqualityComparer<T>.Default.Equals(actual, expected)) return;
        Console.WriteLine($"FAIL {name}: got {actual}, want {expected}");
        failures++;
    }
}
