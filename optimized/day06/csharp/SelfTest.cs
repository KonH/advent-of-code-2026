using System.Text;

namespace AoC2026.Day06;

/// <summary>Puzzle examples plus randomized grids, runnable from the AOT binary via --self-test.</summary>
public static class SelfTest
{
    private const string Example = "7-8\n6-9,8\n1-4,6\n5-7,6,2\n9-2,4\n3-1\n8-3\n";

    public static int Run()
    {
        var failures = 0;
        var g = Solution.Parse(B(Example));
        Check("example lights", g.Lights, 9, ref failures);
        Check("part1 example", Solution.Part1(g), 6L, ref failures);
        Check("part2 example", Solution.Place(g, [new(1, 11, 20), new(2, 10, 22), new(3, 12, 20)], 7), (12L, 22L), ref failures);
        Check("part2 spacing 2", Solution.Place(g, [new(1, 22, 40), new(2, 20, 44), new(3, 24, 40)], 7), (24L, 44L), ref failures);
        Check("duplicates", Solution.Parse(B("1-2\n2-1\n3-1,4\n4-2\n")).Lights, 4, ref failures);
        var rng = new Random(6);
        for (var trial = 0; trial < 200; trial++)
        {
            var n = 3 + 2 * rng.Next(12);
            var ids = Enumerable.Range(1, 3000).ToArray();
            rng.Shuffle(ids);
            int At(int r, int c) => ids[r * n + c];
            var wires = new List<int>[n * n];
            for (var i = 0; i < n * n; i++) wires[i] = [];
            void Wire(int i, int j)
            {
                if (rng.Next(2) == 1) (i, j) = (j, i);
                wires[i].Add(j);
                if (rng.Next(10) == 0) wires[j].Add(i);
            }
            for (var r = 0; r < n; r++)
                for (var c = 0; c < n; c++)
                {
                    if (c + 1 < n) Wire(r * n + c, r * n + c + 1);
                    if (r + 1 < n) Wire(r * n + c, (r + 1) * n + c);
                }
            var order = Enumerable.Range(0, n * n).ToArray();
            rng.Shuffle(order);
            var sb = new StringBuilder();
            foreach (var i in order)
                if (wires[i].Count > 0) sb.Append(ids[i]).Append('-').AppendJoin(',', wires[i].Select(k => ids[k])).Append('\n');
            var gr = Solution.Parse(B(sb.ToString()));
            Check("random lights", gr.Lights, n * n, ref failures);
            Check("random centre", Solution.Part1(gr), (long)At(n / 2, n / 2), ref failures);
            bool sw = rng.Next(2) == 1;
            long sx = rng.Next(2) == 1 ? 1 : -1, sy = rng.Next(2) == 1 ? 1 : -1, sp = 1 + rng.Next(5);
            (long, long) Plane(int r, int c) => sw ? (100 + sp * sx * c, 200 + sp * sy * r) : (100 + sp * sx * r, 200 + sp * sy * c);
            int r0 = rng.Next(n), c0 = rng.Next(n), r1 = rng.Next(n), c1 = rng.Next(n), r2 = rng.Next(n), c2 = rng.Next(n);
            if ((r0 == r1 && c0 == c1) || (r0 - r1) * (c0 - c2) == (r0 - r2) * (c0 - c1)) continue;
            Anchor Mk(int r, int c) { var p = Plane(r, c); return new(At(r, c), p.Item1, p.Item2); }
            int rt = rng.Next(n), ct = rng.Next(n);
            Check("random placement", Solution.Place(gr, [Mk(r0, c0), Mk(r1, c1), Mk(r2, c2)], At(rt, ct)), Plane(rt, ct), ref failures);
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
