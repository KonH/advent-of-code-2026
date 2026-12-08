using System.Text;

namespace AoC2026.Day07;

/// <summary>Puzzle examples plus randomized consistency checks, runnable from the AOT binary via --self-test.</summary>
public static class SelfTest
{
    private const string Example = "A is at 10606,13707\nB is +17,-161 from A\nC is -91,+60 from D\nE is at 10379,13888\n" +
                                   "G is +0,-0 from H\nSHOVEL is between F and C\nF is at 9960,13817\nD is between E and B\n";
    private const string Backwards = "M is between P and Q\nP is +2,+0 from Q\nM is at 5,5\nX is -1,+3 from Q\nZ is between X and UNKNOWN\n";

    public static int Run()
    {
        var failures = 0;
        var m = Solution.Parse(B(Example));
        var pos = Solution.Resolve(m);
        Check("example B", pos[m.Find("B")], (10623L, 13546L), ref failures);
        Check("example D", pos[m.Find("D")], (10501L, 13717L), ref failures);
        Check("example G", pos[m.Find("G")], null, ref failures);
        Check("part1 example", Solution.Part1(m), "10185,13797", ref failures);
        foreach (var nm in new[] { "A", "B", "C", "D", "E", "F", "G", "H", "SHOVEL" })
            Check("solver agrees " + nm, Solution.Solve(m, m.Find(nm)), pos[m.Find(nm)], ref failures);
        var back = Solution.Parse(B(Backwards));
        Check("forward cannot place X", Solution.Resolve(back)[back.Find("X")], null, ref failures);
        Check("part2 backwards", Solution.Part2(back), "3,8", ref failures);
        Check("Z unknown", Solution.Solve(back, back.Find("Z")), null, ref failures);
        var lng = Solution.Parse(B("ABCDEFGHIJKLM is at 1,2\nABCDEFGHI is +2,+2 from ABCDEFGHIJKLM\nX is between ABCDEFGHI and ABCDEFGHIJKLM\n"));
        Check("long names", Solution.Part2(lng), "2,3", ref failures);

        var rng = new Random(7);
        static string Name(int i)
        {
            var s = "";
            for (var v = i + 1; v > 0; v = (v - 1) / 26) s = (char)('A' + (v - 1) % 26) + s;
            return s;
        }
        for (var trial = 0; trial < 300; trial++)
        {
            var n = 5 + rng.Next(120);
            var all = new List<(long, long)>();
            for (var i = 0; i < n; i++) all.Add((rng.Next(2000) * 2L, rng.Next(2000) * 2L));
            var sb = new StringBuilder();
            var rules = n + rng.Next(n);
            for (var k = 0; k < rules; k++)
            {
                var t = rng.Next(all.Count);
                var kind = rng.Next(10);
                if (kind == 0) sb.Append($"{Name(t)} is at {all[t].Item1},{all[t].Item2}\n");
                else if (kind < 5)
                {
                    var a = rng.Next(all.Count);
                    long dx = all[t].Item1 - all[a].Item1, dy = all[t].Item2 - all[a].Item2;
                    sb.Append($"{Name(t)} is {(dx < 0 ? "" : "+")}{dx},{(dy < 0 ? "" : "+")}{dy} from {Name(a)}\n");
                }
                else
                {
                    int a = rng.Next(all.Count), b = rng.Next(all.Count);
                    if ((all[a].Item1 + all[b].Item1) % 2 != 0 || (all[a].Item2 + all[b].Item2) % 2 != 0) continue;
                    all.Add(((all[a].Item1 + all[b].Item1) / 2, (all[a].Item2 + all[b].Item2) / 2));
                    sb.Append($"{Name(all.Count - 1)} is between {Name(a)} and {Name(b)}\n");
                }
            }
            var g = Solution.Parse(B(sb.ToString()));
            var fwd = Solution.Resolve(g);
            for (var i = 0; i < all.Count; i++)
            {
                var id = g.Find(Name(i));
                if (id < 0) continue;
                var s = Solution.Solve(g, id);
                if (fwd[id] is { } f) { Check("forward = truth", f, all[i], ref failures); Check("solver places forward", s.HasValue, true, ref failures); }
                if (s is { } sv) Check("solver = truth", sv, all[i], ref failures);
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
