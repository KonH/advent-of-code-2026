namespace AoC2026.Day06;

/// <summary>The wiring manual as an undirected graph: <c>Adjacent[id]</c> lists the neighbours of light
/// <c>id</c> (empty for unused ids), <c>Ids</c> holds every light id that occurs, in first-seen order.</summary>
public sealed record Graph(List<int>[] Adjacent, int[] Ids);

/// <summary>The untangled square: <c>Cells[row * Size + col]</c> is the light id at that position.</summary>
public sealed record Grid(int Size, int[] Cells)
{
    public int this[int row, int col] => Cells[row * Size + col];
}

/// <summary>One of the eight rotations/reflections of the square: maps a grid offset (dRow, dCol) to (dx, dy),
/// optionally swapping the axes and flipping each sign.</summary>
public readonly record struct Orientation(bool Swap, int SignX, int SignY)
{
    public static readonly Orientation[] All =
        [.. from swap in new[] { false, true } from sx in new[] { 1, -1 } from sy in new[] { 1, -1 } select new Orientation(swap, sx, sy)];

    public (long X, long Y) Apply(long dRow, long dCol) =>
        Swap ? (SignX * dCol, SignY * dRow) : (SignX * dRow, SignY * dCol);
}

/// <summary>A light that must end up at the given coordinates.</summary>
public readonly record struct Anchor(int Id, long X, long Y);

public static class Solution
{
    /// <summary>Lines <c>7-8</c> / <c>5-7,6,2</c>: a light id, a dash, and the ids it is wired to (both directions).</summary>
    public static Graph Parse(string text)
    {
        var edges = new List<(int A, int B)>();
        var maxId = 0;
        foreach (var line in text.AsSpan().EnumerateLines())
        {
            if (line.IsWhiteSpace()) continue;
            var dash = line.IndexOf('-');
            var a = int.Parse(line[..dash]);
            maxId = Math.Max(maxId, a);
            foreach (var range in line[(dash + 1)..].Split(','))
            {
                var b = int.Parse(line[(dash + 1)..][range]);
                maxId = Math.Max(maxId, b);
                edges.Add((a, b));
            }
        }
        var adjacent = new List<int>[maxId + 1];
        var ids = new List<int>();
        foreach (var (a, b) in edges)
        {
            Link(a, b);
            Link(b, a);
        }
        return new Graph(adjacent, ids.ToArray());

        void Link(int from, int to)
        {
            if (adjacent[from] is not { } list)
            {
                adjacent[from] = list = [];
                ids.Add(from);
            }
            if (!list.Contains(to)) list.Add(to);
        }
    }

    /// <summary>Breadth-first search: the number of wires between <paramref name="start"/> and every light.</summary>
    public static int[] Distances(Graph g, int start)
    {
        var dist = new int[g.Adjacent.Length];
        Array.Fill(dist, -1);
        dist[start] = 0;
        var queue = new Queue<int>([start]);
        while (queue.TryDequeue(out var v))
            foreach (var w in g.Adjacent[v])
                if (dist[w] < 0)
                {
                    dist[w] = dist[v] + 1;
                    queue.Enqueue(w);
                }
        return dist;
    }

    /// <summary>
    /// Untangles the graph into its square: the corners are the only lights with two wires. In a grid the
    /// graph distance from a corner is the Manhattan distance, so with corner A at (0, 0) and an adjacent corner B
    /// at (0, n-1): dA = r + c and dB = r + (n-1-c), which gives r and c of every light.
    /// </summary>
    public static Grid Untangle(Graph g)
    {
        var n = (int)Math.Round(Math.Sqrt(g.Ids.Length));
        var corners = g.Ids.Where(id => g.Adjacent[id].Count == 2).ToArray();
        var fromA = Distances(g, corners[0]);
        var cornerB = corners.First(id => fromA[id] == n - 1);
        var fromB = Distances(g, cornerB);
        var cells = new int[n * n];
        foreach (var id in g.Ids)
        {
            var row = (fromA[id] + fromB[id] - (n - 1)) / 2;
            var col = (fromA[id] - fromB[id] + (n - 1)) / 2;
            cells[row * n + col] = id;
        }
        return new Grid(n, cells);
    }

    public static long Part1(Graph input)
    {
        var grid = Untangle(input);
        return grid[grid.Size / 2, grid.Size / 2];
    }

    /// <summary>Part 2: lights 1, 2 and 3 must land on these coordinates (from the puzzle statement).</summary>
    public static readonly Anchor[] Anchors = [new(1, 47, 30), new(2, 29, 59), new(3, 56, 35)];

    public const int TargetId = 2026;

    /// <summary>
    /// Places the untangled square on the plane so that the anchors land on their coordinates: try the eight
    /// orientations; for each, the spacing between neighbouring lights is fixed by the first anchor pair and
    /// must reproduce every anchor exactly. Returns where light <paramref name="id"/> ends up.
    /// </summary>
    public static (long X, long Y) Place(Graph g, Anchor[] anchors, int id)
    {
        var grid = Untangle(g);
        var where = new (int Row, int Col)[g.Adjacent.Length];
        for (var i = 0; i < grid.Cells.Length; i++) where[grid.Cells[i]] = (i / grid.Size, i % grid.Size);
        var origin = anchors[0];
        var (r0, c0) = where[origin.Id];

        foreach (var o in Orientation.All)
        {
            var (ux, uy) = o.Apply(where[anchors[1].Id].Row - r0, where[anchors[1].Id].Col - c0);
            var (dx, dy) = (anchors[1].X - origin.X, anchors[1].Y - origin.Y);
            // spacing = how many plane units one wire spans; taken from the first non-zero axis
            var spacing = ux != 0 ? dx / ux : dy / uy;
            if (spacing <= 0) continue;
            var fits = anchors.All(a =>
            {
                var (x, y) = o.Apply(where[a.Id].Row - r0, where[a.Id].Col - c0);
                return origin.X + spacing * x == a.X && origin.Y + spacing * y == a.Y;
            });
            if (!fits) continue;
            var (tx, ty) = o.Apply(where[id].Row - r0, where[id].Col - c0);
            return (origin.X + spacing * tx, origin.Y + spacing * ty);
        }
        throw new InvalidOperationException("no orientation matches the anchors");
    }

    public static string Part2(Graph input) => Place(input, Anchors, TargetId) is var (x, y) ? $"{x},{y}" : "";
}
