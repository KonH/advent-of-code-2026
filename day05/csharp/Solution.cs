using System.Text.RegularExpressions;

namespace AoC2026.Day05;

public enum Op { Append, Multiply, Divide, Replace, Octal, Backspace }

/// <summary>One microwave button. <c>A</c> is the operand (and <c>Scale</c> = 10^digits(A) for Append);
/// <c>From</c>/<c>To</c> are the digit strings of a replace button.</summary>
public readonly record struct Button(Op Op, long A = 0, long Scale = 1, string From = "", string To = "")
{
    public long Press(long v) => Op switch
    {
        Op.Append => v == 0 ? A : v * Scale + A,
        Op.Multiply => v * A,
        Op.Divide => v / A,
        Op.Replace => long.Parse(v.ToString().Replace(From, To)),
        Op.Octal => ToOctalDigits(v),
        Op.Backspace => v / 10,
        _ => throw new InvalidOperationException(),
    };

    /// <summary>Reads the base-8 digits of <paramref name="v"/> as a decimal number (123 -> 173).</summary>
    private static long ToOctalDigits(long v)
    {
        long result = 0, place = 1;
        for (; v > 0; v /= 8, place *= 10) result += v % 8 * place;
        return result;
    }
}

public static partial class Solution
{
    [GeneratedRegex(@"\[([^\]]+)\]")]
    private static partial Regex ButtonRegex();

    /// <summary>The buttons, in input order: <c>[6] [*8] [/3] [1->9] [oct] [bksp]</c>.</summary>
    public static Button[] Parse(string text) =>
        ButtonRegex().Matches(text).Select(m => ParseButton(m.Groups[1].Value)).ToArray();

    private static Button ParseButton(string s) => s switch
    {
        "oct" => new(Op.Octal),
        "bksp" => new(Op.Backspace),
        ['*', .. var a] => new(Op.Multiply, long.Parse(a)),
        ['/', .. var a] => new(Op.Divide, long.Parse(a)),
        _ when s.Split("->") is [var from, var to] => new(Op.Replace, From: from, To: to),
        _ => new(Op.Append, long.Parse(s), Scale: (long)Math.Pow(10, s.Length)),
    };

    /// <summary>
    /// Every value reachable from 0 with at most <paramref name="presses"/> presses: breadth-first search by layers,
    /// where only values not seen before are expanded again (an earlier value has at least as many presses left).
    /// </summary>
    public static HashSet<long> Reachable(Button[] buttons, int presses)
    {
        var seen = new HashSet<long> { 0 };
        List<long> frontier = [0], next = [];
        for (var step = 0; step < presses && frontier.Count > 0; step++)
        {
            next.Clear();
            foreach (var v in frontier)
                foreach (var b in buttons)
                {
                    var w = b.Press(v);
                    if (seen.Add(w)) next.Add(w);
                }
            (frontier, next) = (next, frontier);
        }
        return seen;
    }

    public static long Part1(Button[] input) => Reachable(input, 3).Sum();

    /// <summary>The screen shows at most four digits; a press that would exceed them does nothing.</summary>
    public const int ScreenLimit = 9999;

    /// <summary>
    /// Every value the four-digit screen can show after any number of presses: a graph search over the 10 000
    /// possible screen values (nodes) where each button is an edge; a <c>bool[]</c> marks visited values.
    /// </summary>
    public static bool[] ReachableOnScreen(Button[] buttons)
    {
        var seen = new bool[ScreenLimit + 1];
        seen[0] = true;
        var stack = new Stack<int>([0]);
        while (stack.TryPop(out var v))
            foreach (var b in buttons)
                if (b.Press(v) is var w and <= ScreenLimit && !seen[w])
                {
                    seen[w] = true;
                    stack.Push((int)w);
                }
        return seen;
    }

    public static long Part2(Button[] input) =>
        ReachableOnScreen(input).Select((reached, v) => reached ? (long)v : 0).Sum();
}
