using System.Text;

namespace AoC2026.Day05;

/// <summary>Puzzle examples, runnable from the AOT binary via --self-test.</summary>
public static class SelfTest
{
    private const string Example = "[9] [*9] [/2] [1->9] [oct] [bksp]\n";

    public static int Run()
    {
        var failures = 0;
        Button One(string s) => Solution.Parse(B(s))[0];
        foreach (var (b, v, want) in new[] { ("[3]", 0L, 3L), ("[3]", 3, 33), ("[*11]", 123, 1353), ("[/7]", 118, 16),
                     ("[1->8]", 101, 808), ("[0->8]", 0, 8), ("[oct]", 123, 173), ("[oct]", 173, 255), ("[bksp]", 26, 2),
                     ("[1->0]", 10, 0), ("[12->3]", 1212, 33) })
            Check($"{b} on {v}", One(b).Press(v), want, ref failures);
        var input = Solution.Parse(B(Example));
        Check("example reachable count", Solution.ReachableCount(input, 3), 22, ref failures);
        Check("part1 example", Solution.Part1(input), 4268L, ref failures);
        Check("part2 example", Solution.Part2(input), 35332647L, ref failures);
        // the per-layer loops agree with the general press on every screen value
        var layer = Enumerable.Range(0, 10000).Select(i => (uint)i).ToArray();
        var res = new uint[10001];
        foreach (var b in Solution.Parse(B("[7] [*3] [/7] [3->5] [0->9] [oct] [bksp] [12]")))
        {
            Solution.ApplyLayer(b, layer, res);
            for (var v = 0; v < 10000; v++)
            {
                var w = b.Press(v);
                var want = w > Solution.Limit ? (uint)Solution.Limit + 1 : (uint)w;
                if (res[v] != want) { Check($"{b.Op} on {v}", res[v], want, ref failures); break; }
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
}
