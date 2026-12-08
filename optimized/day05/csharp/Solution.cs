using System.Runtime.CompilerServices;
using System.Text;

namespace AoC2026.Day05;

public enum Op : byte { Append, Multiply, Divide, Replace, Octal, Backspace, ReplaceString }

/// <summary>One button, pre-digested for integer arithmetic: append = v·Scale + A; divide = (v·Magic) >> 40 with
/// Magic = ⌈2^40 / A⌉ (exact for v &lt; 2^24); replace digit From→To = v + (To − From)·Σ10^i over matching digits.</summary>
public readonly record struct Button(Op Op, long A = 0, long Scale = 1, ulong Magic = 0, int From = 0, int To = 0,
    string FromStr = "", string ToStr = "")
{
    /// <summary>General press (any non-negative value).</summary>
    public long Press(long v) => Op switch
    {
        Op.Append => v == 0 ? A : v * Scale + A,
        Op.Multiply => v * A,
        Op.Divide => v / A,
        Op.Replace => ReplaceDigits(v),
        Op.ReplaceString => long.Parse(v.ToString().Replace(FromStr, ToStr)),
        Op.Octal => OctalDigits(v),
        Op.Backspace => v / 10,
        _ => throw new InvalidOperationException(),
    };

    private long ReplaceDigits(long v)
    {
        if (v == 0) return From == 0 ? To : 0;
        long delta = 0;
        for (long place = 1, x = v; x > 0; x /= 10, place *= 10)
            if (x % 10 == From) delta += place;
        return v + (To - From) * delta;
    }

    private static long OctalDigits(long v)
    {
        long r = 0;
        for (long place = 1; v > 0; v >>= 3, place *= 10) r += (v & 7) * place;
        return r;
    }
}

/// <summary>
/// Day 5 (optimized set). Buttons are pure integer arithmetic (no strings). Part 1 (depth 3, ≤ 820 values) uses a
/// small open-addressing set; part 2 is a layered BFS over the 10 000 screen values where each button is applied to a
/// whole layer in one tight loop, and results are inserted branch-free through a byte "seen" table whose extra slot
/// 10000 (refused presses) is permanently set: order[n] = w; n += !seen[w]; seen[w] = 1.
/// </summary>
public static unsafe class Solution
{
    public const int Limit = 9999;
    private const int Refused = Limit + 1;

    public static Button[] Parse(ReadOnlySpan<byte> data)
    {
        var text = Encoding.ASCII.GetString(data);
        var list = new List<Button>();
        for (var open = text.IndexOf('['); open >= 0; open = text.IndexOf('[', open))
        {
            var close = text.IndexOf(']', open);
            list.Add(ParseButton(text[(open + 1)..close]));
            open = close;
        }
        return [.. list];
    }

    private static Button ParseButton(string s)
    {
        if (s == "oct") return new(Op.Octal);
        if (s == "bksp") return new(Op.Backspace);
        if (s[0] == '*') return new(Op.Multiply, long.Parse(s[1..]));
        if (s[0] == '/')
        {
            var a = long.Parse(s[1..]);
            if (a <= 0) throw new DivideByZeroException();
            return new(Op.Divide, a, Magic: ((1UL << 40) + (ulong)a - 1) / (ulong)a);
        }
        if (s.Split("->") is [var f, var t])
            return f.Length == 1 && t.Length == 1 ? new(Op.Replace, From: f[0] - '0', To: t[0] - '0') : new(Op.ReplaceString, FromStr: f, ToStr: t);
        long scale = 1;
        for (var i = 0; i < s.Length; i++) scale *= 10;
        return new(Op.Append, long.Parse(s), scale);
    }

    private static (long Sum, int Count) Depth(Button[] buttons, int presses)
    {
        const int cap = 4096;
        Span<long> slot = stackalloc long[cap];
        slot.Fill(-1);
        long sum = 0;
        var count = 0;
        bool Insert(Span<long> slot, long v, ref long sum, ref int count)
        {
            var h = (int)(((ulong)v * 0x9E3779B97F4A7C15UL) >> 52);
            while (slot[h] != -1)
            {
                if (slot[h] == v) return false;
                h = (h + 1) & (cap - 1);
            }
            slot[h] = v;
            sum += v;
            count++;
            return true;
        }
        Insert(slot, 0, ref sum, ref count);
        var frontier = new List<long> { 0 };
        var next = new List<long>(1024);
        for (var step = 0; step < presses; step++)
        {
            next.Clear();
            foreach (var v in frontier)
                foreach (var b in buttons)
                {
                    var w = b.Press(v);
                    if (Insert(slot, w, ref sum, ref count)) next.Add(w);
                }
            (frontier, next) = (next, frontier);
        }
        return (sum, count);
    }

    public static int ReachableCount(Button[] buttons, int presses) => Depth(buttons, presses).Count;

    public static long Part1(Button[] input) => Depth(input, 3).Sum;

    [MethodImpl(MethodImplOptions.AggressiveInlining)]
    private static uint Clamp(long w) => w > Limit || w < 0 ? Refused : (uint)w;

    /// <summary>One button applied to a whole layer; the operation is fixed per loop.</summary>
    public static void ApplyLayer(in Button b, ReadOnlySpan<uint> layerSpan, Span<uint> resSpan)
    {
        fixed (uint* l = layerSpan, r = resSpan) ApplyLayer(b, l, layerSpan.Length, r);
    }

    private static void ApplyLayer(in Button b, uint* layer, int n, uint* res)
    {
        switch (b.Op)
        {
            case Op.Append:
                for (var i = 0; i < n; i++) res[i] = Clamp(layer[i] == 0 ? b.A : layer[i] * b.Scale + b.A);
                break;
            case Op.Multiply:
                for (var i = 0; i < n; i++) res[i] = Clamp(layer[i] * b.A);
                break;
            case Op.Divide:
                for (var i = 0; i < n; i++) res[i] = (uint)((layer[i] * b.Magic) >> 40);
                break;
            case Op.Backspace:
                for (var i = 0; i < n; i++) res[i] = layer[i] / 10;
                break;
            case Op.Octal:
                for (var i = 0; i < n; i++)
                {
                    var v = layer[i];
                    res[i] = Clamp((v & 7) + 10 * (v >> 3 & 7) + 100 * (v >> 6 & 7) + 1000 * (v >> 9 & 7) + 10000 * (v >> 12 & 7));
                }
                break;
            case Op.Replace:
                {
                    var f = (uint)b.From;
                    long diff = b.To - b.From;
                    for (var i = 0; i < n; i++)
                    {
                        var v = layer[i];
                        uint d0 = v % 10, d1 = v / 10 % 10, d2 = v / 100 % 10, d3 = v / 1000;
                        var delta = (d0 == f ? 1 : 0) + (v >= 10 && d1 == f ? 10 : 0) + (v >= 100 && d2 == f ? 100 : 0) + (v >= 1000 && d3 == f ? 1000 : 0);
                        res[i] = Clamp(v + diff * delta);
                    }
                    break;
                }
            default:
                for (var i = 0; i < n; i++) res[i] = Clamp(b.Press(layer[i]));
                break;
        }
    }

    public static long Part2(Button[] input)
    {
        var seen = stackalloc byte[Refused + 1];
        new Span<byte>(seen, Refused + 1).Clear();
        var order = stackalloc uint[Refused + 1];
        var res = stackalloc uint[Refused + 1];
        seen[0] = 1;
        seen[Refused] = 1;
        order[0] = 0;
        int start = 0, end = 1, tail = 1;
        while (start < end)
        {
            var n = end - start;
            foreach (ref readonly var b in input.AsSpan())
            {
                ApplyLayer(b, order + start, n, res);
                for (var i = 0; i < n; i++) // c <= 10000 by construction; each value enters order once
                {
                    var c = res[i];
                    order[tail] = c;
                    tail += seen[c] ^ 1;
                    seen[c] = 1;
                }
            }
            start = end;
            end = tail;
        }
        long total = 0;
        for (var i = 0; i < tail; i++) total += order[i];
        return total;
    }
}
