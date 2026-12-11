namespace AoC2026.Day11;

/// <summary>Optional condition attached to an instruction.</summary>
public enum Cond { Always, Less, Greater }

/// <summary>One instruction: <c>acc = acc + X</c> or <c>acc = X - acc</c>, run only if the condition holds.</summary>
public readonly record struct Instruction(bool Reflect, long X, Cond Cond, long Y)
{
    public bool Applies(long acc) => Cond switch
    {
        Cond.Less => acc < Y,
        Cond.Greater => acc > Y,
        _ => true,
    };

    public long Apply(long acc) => Reflect ? X - acc : acc + X;

    /// <summary>Input values for which the instruction is executed (the branch that changes acc).</summary>
    public (long Lo, long Hi) TakenRange => Cond switch
    {
        Cond.Less => (Solution.NegInf, Y - 1),
        Cond.Greater => (Y + 1, Solution.PosInf),
        _ => (Solution.NegInf, Solution.PosInf),
    };

    /// <summary>Input values for which the instruction is skipped (acc unchanged).</summary>
    public (long Lo, long Hi) SkippedRange => Cond switch
    {
        Cond.Less => (Y, Solution.PosInf),
        Cond.Greater => (Solution.NegInf, Y),
        _ => (1, 0), // empty
    };

    /// <summary>Maps an interval of inputs through the instruction's operation (a + X or X - a).</summary>
    public (long Lo, long Hi) Map((long Lo, long Hi) iv) => Reflect ? (X - iv.Hi, X - iv.Lo) : (iv.Lo + X, iv.Hi + X);

    /// <summary>Maps an interval of outputs back through the instruction's operation.</summary>
    public (long Lo, long Hi) Unmap((long Lo, long Hi) iv) => Reflect ? (X - iv.Hi, X - iv.Lo) : (iv.Lo - X, iv.Hi - X);
}

/// <summary>
/// Day 11: Sprawling Warehouse. The input is a straight-line program for a one-register machine (the accumulator).
/// Part 1: run the program once with acc = 2026 and report the final accumulator.
/// Part 2: the program is read backwards (location ID in, item number out); count all integer location IDs that
/// produce item 2026. Instead of single values we track sets of values as sorted, disjoint closed intervals and
/// push the target interval {2026} backwards through every instruction: each conditional instruction splits an
/// interval into a "taken" and a "skipped" preimage, each mapped back by the inverse operation.
/// </summary>
public static class Solution
{
    public const long Item = 2026;
    public const long NegInf = long.MinValue / 4;
    public const long PosInf = long.MaxValue / 4;

    public static Instruction[] Parse(string text)
    {
        var lines = text.Split('\n', StringSplitOptions.RemoveEmptyEntries | StringSplitOptions.TrimEntries);
        return lines.Select(ParseLine).ToArray();
    }

    private static Instruction ParseLine(string line)
    {
        var t = line.Split(' ', StringSplitOptions.RemoveEmptyEntries);
        // t: acc = acc + X [if acc < Y]   or   acc = X - acc [if acc < Y]
        var reflect = t[2] != "acc";
        var x = long.Parse(reflect ? t[2] : t[4]);
        var cond = Cond.Always;
        long y = 0;
        if (t.Length > 5)
        {
            cond = t[^2] == "<" ? Cond.Less : Cond.Greater;
            y = long.Parse(t[^1]);
        }
        return new Instruction(reflect, x, cond, y);
    }

    /// <summary>Runs the whole program on one starting accumulator value.</summary>
    public static long Run(Instruction[] program, long acc)
    {
        foreach (var ins in program)
            if (ins.Applies(acc))
                acc = ins.Apply(acc);
        return acc;
    }

    public static long Part1(Instruction[] program) => Run(program, Item);

    /// <summary>All location IDs whose program output is <paramref name="target"/>, as disjoint intervals.</summary>
    public static List<(long Lo, long Hi)> Preimages(Instruction[] program, long target)
    {
        List<(long Lo, long Hi)> set = [(target, target)];
        var next = new List<(long Lo, long Hi)>();
        for (var i = program.Length - 1; i >= 0; i--)
        {
            var ins = program[i];
            next.Clear();
            foreach (var iv in set)
            {
                if (ins.Cond == Cond.Always)
                {
                    next.Add(ins.Unmap(iv));
                    continue;
                }
                if (Intersect(ins.Unmap(iv), ins.TakenRange) is { } taken) next.Add(taken);
                if (Intersect(iv, ins.SkippedRange) is { } skipped) next.Add(skipped);
            }
            (set, next) = (Normalize(next), set);
        }
        return set;
    }

    private static (long Lo, long Hi)? Intersect((long Lo, long Hi) a, (long Lo, long Hi) b)
    {
        var lo = Math.Max(a.Lo, b.Lo);
        var hi = Math.Min(a.Hi, b.Hi);
        return lo <= hi ? (lo, hi) : null;
    }

    /// <summary>Sorts intervals and merges overlapping or adjacent ones.</summary>
    private static List<(long Lo, long Hi)> Normalize(List<(long Lo, long Hi)> list)
    {
        list.Sort();
        var merged = new List<(long Lo, long Hi)>(list.Count);
        foreach (var iv in list)
        {
            if (merged.Count > 0 && iv.Lo <= merged[^1].Hi + 1)
                merged[^1] = (merged[^1].Lo, Math.Max(merged[^1].Hi, iv.Hi));
            else
                merged.Add(iv);
        }
        return merged;
    }

    public static long Part2(Instruction[] program) =>
        Preimages(program, Item).Sum(iv => iv.Hi - iv.Lo + 1);
}
