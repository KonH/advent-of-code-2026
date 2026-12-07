namespace AoC2026.Day07;

/// <summary>How a location is described: absolute coordinates, an offset from another location, or the midpoint of
/// two other locations.</summary>
public enum Kind : byte { At, Offset, Between }

/// <summary>One instruction line "<c>Target</c> is …". <c>A</c>/<c>B</c> are the referenced location ids
/// (−1 when unused), <c>X</c>/<c>Y</c> the absolute coordinates (<see cref="Kind.At"/>) or the offset
/// (<see cref="Kind.Offset"/>).</summary>
public readonly record struct Rule(int Target, Kind Kind, long X, long Y, int A, int B)
{
    /// <summary>The distinct locations this rule needs before it can be evaluated.</summary>
    public IEnumerable<int> Dependencies => Kind switch
    {
        Kind.At => [],
        Kind.Offset => [A],
        _ => A == B ? [A] : [A, B],
    };
}

public readonly record struct Point(long X, long Y)
{
    public static Point operator +(Point p, Point q) => new(p.X + q.X, p.Y + q.Y);
    public static Point Midpoint(Point p, Point q) => new((p.X + q.X) / 2, (p.Y + q.Y) / 2);
    public override string ToString() => $"{X},{Y}";
}

/// <summary>Every location name mapped to a dense id (first-seen order), plus all instruction lines. A location may
/// be described by several rules (some of them unusable because they reference unknown names).</summary>
public sealed record Input(Dictionary<string, int> Ids, Rule[] Rules)
{
    public int Count => Ids.Count;
}

public static class Solution
{
    public const string Target = "SHOVEL";
    public const string Part2Target = "X";

    /// <summary>Lines <c>X is at 1,2</c> / <c>Y is -2,+8 from X</c> / <c>Z is between X and Y</c>.</summary>
    public static Input Parse(string text)
    {
        var ids = new Dictionary<string, int>();
        int Id(string name) => ids.TryGetValue(name, out var id) ? id : ids[name] = ids.Count;

        var rules = new List<Rule>();
        foreach (var line in text.Split('\n', StringSplitOptions.RemoveEmptyEntries | StringSplitOptions.TrimEntries))
        {
            var w = line.Split(' ');
            var target = Id(w[0]);
            rules.Add(w switch
            {
                [_, "is", "at", var xy] => WithVector(target, Kind.At, xy, -1),
                [_, "is", var delta, "from", var from] => WithVector(target, Kind.Offset, delta, Id(from)),
                [_, "is", "between", var a, "and", var b] => new Rule(target, Kind.Between, 0, 0, Id(a), Id(b)),
                _ => throw new FormatException($"unexpected line: {line}"),
            });
        }
        return new Input(ids, [.. rules]);
    }

    /// <summary>A rule carrying an <c>x,y</c> pair (<c>123,456</c> or <c>-2,+8</c>; <c>long.Parse</c> accepts the sign).</summary>
    private static Rule WithVector(int target, Kind kind, string xy, int from)
    {
        var comma = xy.IndexOf(',');
        return new Rule(target, kind, long.Parse(xy.AsSpan(0, comma)), long.Parse(xy.AsSpan(comma + 1)), from, -1);
    }

    /// <summary>Works out every location that can be derived, in dependency order (a worklist, like Kahn's topological
    /// sort): a rule fires as soon as all its references are known; the first rule to fire fixes its target.
    /// Locations that can never be derived (unknown names, cycles) stay <c>null</c>.</summary>
    public static Point?[] Resolve(Input input)
    {
        var pos = new Point?[input.Count];
        var pending = new int[input.Rules.Length];           // unresolved dependencies per rule
        var waiting = new List<int>?[input.Count];           // rules waiting for each location
        var ready = new Queue<int>();

        for (var r = 0; r < input.Rules.Length; r++)
        {
            foreach (var dep in input.Rules[r].Dependencies)
            {
                pending[r]++;
                (waiting[dep] ??= []).Add(r);
            }
            if (pending[r] == 0) ready.Enqueue(r);
        }

        while (ready.TryDequeue(out var r))
        {
            var rule = input.Rules[r];
            if (pos[rule.Target] is not null) continue;      // already fixed by another (consistent) rule
            pos[rule.Target] = rule.Kind switch
            {
                Kind.At => new Point(rule.X, rule.Y),
                Kind.Offset => pos[rule.A]!.Value + new Point(rule.X, rule.Y),
                _ => Point.Midpoint(pos[rule.A]!.Value, pos[rule.B]!.Value),
            };
            foreach (var next in waiting[rule.Target] ?? [])
                if (--pending[next] == 0) ready.Enqueue(next);
        }
        return pos;
    }

    public static string Part1(Input input) =>
        Resolve(input)[input.Ids[Target]]?.ToString() ?? throw new InvalidOperationException("SHOVEL cannot be located");

    /// <summary>Treats every rule as a linear equation over the unknown coordinates of all locations and solves the
    /// whole system at once (Gauss–Jordan elimination with exact fractions), so information may flow in any direction:
    /// <c>T = A + d</c>, <c>2T = A + B</c> and <c>T = c</c>. x and y share the same coefficients, so each equation carries
    /// two right-hand sides. Returns the locations whose coordinates the system pins down uniquely.</summary>
    public static Dictionary<int, (Fraction X, Fraction Y)> SolveAll(Input input)
    {
        // pivot column -> fully reduced row (sparse coefficients) with its two right-hand sides
        var pivots = new Dictionary<int, Equation>();
        foreach (var rule in input.Rules)
        {
            var eq = Equation.From(rule);
            // eliminate the existing pivot columns from the new equation
            foreach (var col in eq.Coefficients.Keys.Where(pivots.ContainsKey).ToList())
                if (eq.Coefficients.TryGetValue(col, out var f)) eq.Subtract(pivots[col], f);
            if (eq.Coefficients.Count == 0)
            {
                if (!eq.X.IsZero || !eq.Y.IsZero) throw new InvalidOperationException("contradictory instructions");
                continue;                                     // redundant: already implied by earlier rules
            }
            var pivot = eq.Coefficients.Keys.Min();
            eq.Scale(eq.Coefficients[pivot]);
            // keep the system fully reduced: remove the new pivot column from every older row
            foreach (var row in pivots.Values)
                if (row.Coefficients.TryGetValue(pivot, out var g)) row.Subtract(eq, g);
            pivots[pivot] = eq;
        }
        // a row with a single coefficient reads "1·loc = (x, y)": that location is determined
        return pivots.Where(p => p.Value.Coefficients.Count == 1).ToDictionary(p => p.Key, p => (p.Value.X, p.Value.Y));
    }

    public static string Part2(Input input) =>
        SolveAll(input).TryGetValue(input.Ids[Part2Target], out var p) && p.X.IsInteger && p.Y.IsInteger
            ? $"{p.X},{p.Y}"
            : throw new InvalidOperationException("X cannot be located");
}

/// <summary>One linear equation <c>Σ coef·pos[loc] = (X, Y)</c> stored sparsely (at most a handful of terms).</summary>
public sealed class Equation(Dictionary<int, Fraction> coefficients, Fraction x, Fraction y)
{
    public Dictionary<int, Fraction> Coefficients { get; } = coefficients;
    public Fraction X { get; private set; } = x;
    public Fraction Y { get; private set; } = y;

    /// <summary>At: <c>T = (x, y)</c>; Offset: <c>T − A = (dx, dy)</c>; Between: <c>2T − A − B = 0</c>.</summary>
    public static Equation From(Rule r)
    {
        var eq = new Equation([], r.X, r.Y);
        switch (r.Kind)
        {
            case Kind.At: eq.Add(r.Target, 1); break;
            case Kind.Offset: eq.Add(r.Target, 1); eq.Add(r.A, -1); break;
            default: eq.Add(r.Target, 2); eq.Add(r.A, -1); eq.Add(r.B, -1); break;
        }
        return eq;
    }

    private void Add(int col, Fraction value)
    {
        var sum = Coefficients.GetValueOrDefault(col, 0) + value;
        if (sum.IsZero) Coefficients.Remove(col);
        else Coefficients[col] = sum;
    }

    /// <summary>this −= factor · other</summary>
    public void Subtract(Equation other, Fraction factor)
    {
        foreach (var (col, value) in other.Coefficients) Add(col, -(factor * value));
        X -= factor * other.X;
        Y -= factor * other.Y;
    }

    /// <summary>this /= divisor</summary>
    public void Scale(Fraction divisor)
    {
        foreach (var col in Coefficients.Keys.ToList()) Coefficients[col] /= divisor;
        X /= divisor;
        Y /= divisor;
    }
}

/// <summary>An exact rational number <c>Num/Den</c> (Den &gt; 0, lowest terms); overflow is checked.</summary>
public readonly record struct Fraction
{
    public long Num { get; }
    public long Den { get; }

    public Fraction(long num, long den = 1)
    {
        if (den < 0) (num, den) = (-num, -den);
        var g = Gcd(Math.Abs(num), den);
        (Num, Den) = g > 1 ? (num / g, den / g) : (num, den);
    }

    private static long Gcd(long a, long b) => b == 0 ? a : Gcd(b, a % b);

    public bool IsZero => Num == 0;
    public bool IsInteger => Den == 1;

    public static implicit operator Fraction(long value) => new(value);
    public static Fraction operator -(Fraction a) => new(-a.Num, a.Den);
    public static Fraction operator +(Fraction a, Fraction b) => checked(new(a.Num * b.Den + b.Num * a.Den, a.Den * b.Den));
    public static Fraction operator -(Fraction a, Fraction b) => a + -b;
    public static Fraction operator *(Fraction a, Fraction b) => checked(new(a.Num * b.Num, a.Den * b.Den));
    public static Fraction operator /(Fraction a, Fraction b) => checked(new(a.Num * b.Den, a.Den * b.Num));
    public override string ToString() => Den == 1 ? $"{Num}" : $"{Num}/{Den}";
}
