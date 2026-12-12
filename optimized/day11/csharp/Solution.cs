using System.Runtime.CompilerServices;
using System.Runtime.InteropServices;

namespace AoC2026.Day11;

/// <summary>One instruction: acc = acc + X or acc = X - acc, executed only if the condition holds.</summary>
public struct Instruction
{
    public long X, Y;
    public byte Reflect;
    /// <summary>0 = always, 1 = acc &lt; Y, 2 = acc &gt; Y.</summary>
    public byte Cond;
}

/// <summary>A backward step; consecutive unconditional instructions are composed into one shift v → v + A
/// or one reflection v → A - v.</summary>
public struct Step
{
    public long A, B;
    public byte Reflect, Cond;
}

/// <summary>Closed interval; ±2^62 stand for unbounded ends.</summary>
public struct Interval
{
    public long Lo, Hi;
    public Interval(long lo, long hi) { Lo = lo; Hi = hi; }
}

/// <summary>The parsed program and its fused backward steps.</summary>
public sealed class Input
{
    public Instruction[] Program = [];
    public Step[] Backward = [];
    public bool Ok;
}

/// <summary>
/// Day 11 (optimized set): Sprawling Warehouse.
/// <para>Part 2 walks the program backwards from the output interval [2026, 2026], keeping the set of values as a
/// list of closed intervals that is always sorted, disjoint and non-adjacent. With that invariant every backward
/// step is linear in the number of intervals: an unconditional add shifts every interval (order preserved), an
/// unconditional reflection turns [lo, hi] into [X - hi, X - lo] in reversed order, and a conditional step produces
/// two individually ordered streams (preimages from the "taken" region and originals from the "skipped" region)
/// that lie on opposite sides of Y, so they are written one after the other and only the junction between them can
/// be adjacent. The needed source range is found by binary search. Consecutive unconditional instructions are fused
/// during parsing, and the scratch buffers are kept (capacity only) between calls.</para>
/// </summary>
public static unsafe class Solution
{
    public const long Item = 2026;
    public const long NegInf = -(1L << 62);
    public const long PosInf = 1L << 62;

    // ---------------------------------------------------------------------------------------------------------
    // Parsing

    private ref struct Scanner
    {
        public ReadOnlySpan<byte> S;
        public int P;

        public void Skip()
        {
            while (P < S.Length && S[P] is (byte)' ' or (byte)'\t' or (byte)'\n' or (byte)'\r' or 0x0c or 0x0b) P++;
        }

        public bool Literal(byte c)
        {
            Skip();
            if (P < S.Length && S[P] == c) { P++; return true; }
            return false;
        }

        public bool Word(ReadOnlySpan<byte> w)
        {
            Skip();
            if (S.Length - P >= w.Length && S.Slice(P, w.Length).SequenceEqual(w)) { P += w.Length; return true; }
            return false;
        }

        public bool Integer(out long value)
        {
            value = 0;
            Skip();
            bool neg = false;
            if (P < S.Length && (S[P] == '-' || S[P] == '+')) { neg = S[P] == '-'; P++; }
            if (P >= S.Length || S[P] < '0' || S[P] > '9') return false;
            ulong v = 0;
            while (P < S.Length && S[P] >= '0' && S[P] <= '9') { v = v * 10 + (ulong)(S[P] - '0'); P++; }
            value = neg ? -(long)v : (long)v;
            return true;
        }
    }

    /// <summary>Grammar per instruction: acc = ( acc + X | X - acc ) [ if acc (&lt; | &gt;) Y ]</summary>
    private static bool ParseProgram(ReadOnlySpan<byte> data, List<Instruction> output)
    {
        var sc = new Scanner { S = data, P = 0 };
        while (true)
        {
            sc.Skip();
            if (sc.P >= data.Length) return true;
            Instruction ins = default;
            if (!sc.Word("acc"u8) || !sc.Literal((byte)'=')) return false;
            sc.Skip();
            if (sc.P >= data.Length) return false;
            if (data[sc.P] == 'a')
            {
                if (!sc.Word("acc"u8) || !sc.Literal((byte)'+') || !sc.Integer(out ins.X)) return false;
                ins.Reflect = 0;
            }
            else
            {
                if (!sc.Integer(out ins.X) || !sc.Literal((byte)'-') || !sc.Word("acc"u8)) return false;
                ins.Reflect = 1;
            }
            sc.Skip();
            if (sc.P < data.Length && data[sc.P] == 'i')
            {
                if (!sc.Word("if"u8) || !sc.Word("acc"u8)) return false;
                sc.Skip();
                if (sc.P >= data.Length || (data[sc.P] != '<' && data[sc.P] != '>')) return false;
                ins.Cond = data[sc.P] == '<' ? (byte)1 : (byte)2;
                sc.P++;
                if (!sc.Integer(out ins.Y)) return false;
            }
            output.Add(ins);
        }
    }

    /// <summary>Composes the backward maps of consecutive unconditional instructions (last instruction first).</summary>
    private static Step[] BuildBackward(Instruction[] prog)
    {
        var steps = new List<Step>(prog.Length);
        int i = prog.Length - 1;
        while (i >= 0)
        {
            var ins = prog[i];
            if (ins.Cond != 0)
            {
                steps.Add(new Step { A = ins.X, B = ins.Y, Reflect = ins.Reflect, Cond = ins.Cond });
                i--;
                continue;
            }
            bool refl = ins.Reflect != 0;
            long a = -ins.X, c = ins.X;
            i--;
            while (i >= 0 && prog[i].Cond == 0)
            {
                var nx = prog[i];
                if (nx.Reflect == 0)
                {
                    if (!refl) a -= nx.X; else c -= nx.X;
                }
                else if (!refl)
                {
                    refl = true;
                    c = nx.X - a;
                }
                else
                {
                    refl = false;
                    a = nx.X - c;
                }
                i--;
            }
            steps.Add(new Step { A = refl ? c : a, B = 0, Reflect = refl ? (byte)1 : (byte)0, Cond = 0 });
        }
        return steps.ToArray();
    }

    public static Input Parse(ReadOnlySpan<byte> data)
    {
        var list = new List<Instruction>(256);
        var input = new Input();
        input.Ok = ParseProgram(data, list);
        input.Program = input.Ok ? list.ToArray() : [];
        if (input.Ok) input.Backward = BuildBackward(input.Program);
        return input;
    }

    /// <summary>Runs the whole program on one starting accumulator value.</summary>
    public static long Run(Input input, long acc)
    {
        foreach (var ins in input.Program)
        {
            bool applies = ins.Cond == 0 || (ins.Cond == 1 ? acc < ins.Y : acc > ins.Y);
            if (applies) acc = ins.Reflect != 0 ? ins.X - acc : acc + ins.X;
        }
        return acc;
    }

    public static long Part1(Input input) => Run(input, Item);

    // ---------------------------------------------------------------------------------------------------------
    // Backward interval propagation

    // Scratch buffers in unmanaged memory (never move, kept between calls for their capacity only).
    [ThreadStatic] private static Interval* t_a;
    [ThreadStatic] private static Interval* t_b;
    [ThreadStatic] private static int t_cap;

    /// <summary>First index with Hi &gt;= v.</summary>
    [MethodImpl(MethodImplOptions.AggressiveInlining)]
    private static int FirstHiGe(Interval* s, int k, long v)
    {
        int lo = 0, hi = k;
        while (lo < hi)
        {
            int m = (lo + hi) >> 1;
            if (s[m].Hi < v) lo = m + 1; else hi = m;
        }
        return lo;
    }

    /// <summary>Number of intervals with Lo &lt;= v.</summary>
    [MethodImpl(MethodImplOptions.AggressiveInlining)]
    private static int FirstLoGt(Interval* s, int k, long v)
    {
        int lo = 0, hi = k;
        while (lo < hi)
        {
            int m = (lo + hi) >> 1;
            if (s[m].Lo <= v) lo = m + 1; else hi = m;
        }
        return lo;
    }

    /// <summary>Writes the backward image of s[0, k) under a conditional step; returns (count, left stream length).</summary>
    private static (int Count, int Left) ConditionalStep(Interval* s, int k, Interval* d, in Step st)
    {
        long x = st.A, y = st.B;
        int n = 0, left;
        if (st.Cond == 1)
        {
            // left = taken region (-inf, y-1]: preimages; right = skipped region [y, +inf): originals
            long thi = y - 1;
            if (st.Reflect == 0)
            {
                // mapped = s - x (ascending); prefix with mapped.lo <= thi <=> lo <= thi + x
                int j = FirstLoGt(s, k, thi + x);
                for (int q = 0; q < j; q++) d[n++] = new Interval(s[q].Lo - x, s[q].Hi - x);
                if (j > 0 && d[n - 1].Hi > thi) d[n - 1].Hi = thi;
            }
            else
            {
                // mapped ascending = reversed s, mapped = (x - hi, x - lo); suffix with hi >= x - thi
                int a = FirstHiGe(s, k, x - thi);
                for (int q = k - 1; q >= a; q--) d[n++] = new Interval(x - s[q].Hi, x - s[q].Lo);
                if (k > a && d[n - 1].Hi > thi) d[n - 1].Hi = thi;
            }
            left = n;
            int i = FirstHiGe(s, k, y);
            if (i < k)
            {
                Buffer.MemoryCopy(s + i, d + n, (k - i) * sizeof(Interval), (k - i) * sizeof(Interval));
                if (d[n].Lo < y) d[n].Lo = y;
                n += k - i;
            }
        }
        else
        {
            // left = skipped region (-inf, y]: originals; right = taken region [y+1, +inf): preimages
            int j = FirstLoGt(s, k, y);
            if (j > 0)
            {
                Buffer.MemoryCopy(s, d, j * sizeof(Interval), j * sizeof(Interval));
                n = j;
                if (d[n - 1].Hi > y) d[n - 1].Hi = y;
            }
            left = n;
            long tlo = y + 1;
            if (st.Reflect == 0)
            {
                // suffix with mapped.hi >= tlo <=> hi >= tlo + x
                int i = FirstHiGe(s, k, tlo + x);
                int st0 = n;
                for (int q = i; q < k; q++) d[n++] = new Interval(s[q].Lo - x, s[q].Hi - x);
                if (n > st0 && d[st0].Lo < tlo) d[st0].Lo = tlo;
            }
            else
            {
                // prefix with lo <= x - tlo, reversed
                int b = FirstLoGt(s, k, x - tlo);
                int st0 = n;
                for (int q = b - 1; q >= 0; q--) d[n++] = new Interval(x - s[q].Hi, x - s[q].Lo);
                if (n > st0 && d[st0].Lo < tlo) d[st0].Lo = tlo;
            }
        }
        return (n, left);
    }

    /// <summary>Runs the backward propagation; the final intervals are left in t_a[0, k).</summary>
    private static int Propagate(Input input, long target)
    {
        if (t_cap < 1 << 18)
        {
            t_a = (Interval*)NativeMemory.Alloc((nuint)(1 << 18), (nuint)sizeof(Interval));
            t_b = (Interval*)NativeMemory.Alloc((nuint)(1 << 18), (nuint)sizeof(Interval));
            t_cap = 1 << 18;
        }
        Interval* pa = t_a, pb = t_b;
        pa[0] = new Interval(target, target);
        int k = 1;
        foreach (ref readonly var st in input.Backward.AsSpan())
        {
            if (t_cap < 2 * k + 4)
            {
                int nc = 3 * k + 6;
                var na = (Interval*)NativeMemory.Alloc((nuint)nc, (nuint)sizeof(Interval));
                var nb = (Interval*)NativeMemory.Alloc((nuint)nc, (nuint)sizeof(Interval));
                Buffer.MemoryCopy(pa, na, (long)nc * sizeof(Interval), (long)k * sizeof(Interval));
                NativeMemory.Free(t_a);
                NativeMemory.Free(t_b);
                t_a = pa = na;
                t_b = pb = nb;
                t_cap = nc;
            }
            Interval* s = pa;
            Interval* d = pb;
            if (st.Cond == 0)
            {
                if (st.Reflect == 0)
                {
                    long add = st.A;
                    if (add == 0) continue;
                    for (int i = 0; i < k; i++) d[i] = new Interval(s[i].Lo + add, s[i].Hi + add);
                }
                else
                {
                    long c = st.A;
                    for (int i = 0; i < k; i++) d[i] = new Interval(c - s[k - 1 - i].Hi, c - s[k - 1 - i].Lo);
                }
                { var tmp = pa; pa = pb; pb = tmp; }
                t_a = pa;
                t_b = pb;
                pa = t_a;
                pb = t_b;
                continue;
            }
            var (n, left) = ConditionalStep(s, k, d, st);
            if (left > 0 && left < n && d[left].Lo <= d[left - 1].Hi + 1)
            {
                d[left - 1].Hi = Math.Max(d[left - 1].Hi, d[left].Hi);
                Buffer.MemoryCopy(d + left + 1, d + left, (long)(n - left) * sizeof(Interval), (long)(n - left - 1) * sizeof(Interval));
                n--;
            }
            k = n;
            { var tmp = pa; pa = pb; pb = tmp; }
            t_a = pa;
            t_b = pb;
            pa = t_a;
            pb = t_b;
        }
        return k;
    }

    /// <summary>All inputs whose program output is <paramref name="target"/>, as sorted disjoint intervals.</summary>
    public static Interval[] Preimages(Input input, long target)
    {
        if (!input.Ok) return PropagateGeneric(input.Program, target);
        int k = Propagate(input, target);
        return new ReadOnlySpan<Interval>(t_a, k).ToArray();
    }

    /// <summary>General fallback (the baseline algorithm) for inputs the fast parser rejects.</summary>
    private static Interval[] PropagateGeneric(Instruction[] prog, long target)
    {
        var set = new List<Interval> { new(target, target) };
        for (int idx = prog.Length - 1; idx >= 0; idx--)
        {
            var ins = prog[idx];
            var next = new List<Interval>(2 * set.Count);
            foreach (var iv in set)
            {
                var m = ins.Reflect != 0 ? new Interval(ins.X - iv.Hi, ins.X - iv.Lo) : new Interval(iv.Lo - ins.X, iv.Hi - ins.X);
                if (ins.Cond == 0) { next.Add(m); continue; }
                long tlo = ins.Cond == 1 ? NegInf : ins.Y + 1, thi = ins.Cond == 1 ? ins.Y - 1 : PosInf;
                long slo = ins.Cond == 1 ? ins.Y : NegInf, shi = ins.Cond == 1 ? PosInf : ins.Y;
                long lo = Math.Max(m.Lo, tlo), hi = Math.Min(m.Hi, thi);
                if (lo <= hi) next.Add(new Interval(lo, hi));
                lo = Math.Max(iv.Lo, slo); hi = Math.Min(iv.Hi, shi);
                if (lo <= hi) next.Add(new Interval(lo, hi));
            }
            next.Sort((p, q) => p.Lo != q.Lo ? p.Lo.CompareTo(q.Lo) : p.Hi.CompareTo(q.Hi));
            set = [];
            foreach (var iv in next)
            {
                if (set.Count > 0 && iv.Lo <= set[^1].Hi + 1)
                {
                    var last = set[^1];
                    last.Hi = Math.Max(last.Hi, iv.Hi);
                    set[^1] = last;
                }
                else set.Add(iv);
            }
        }
        return set.ToArray();
    }

    /// <summary>Counts all integer location IDs that produce item number 2026.</summary>
    public static long Part2(Input input)
    {
        long sum = 0;
        if (!input.Ok)
        {
            foreach (var iv in PropagateGeneric(input.Program, Item)) sum += iv.Hi - iv.Lo + 1;
            return sum;
        }
        int k = Propagate(input, Item);
        Interval* a = t_a;
        for (int i = 0; i < k; i++) sum += a[i].Hi - a[i].Lo + 1;
        return sum;
    }
}
