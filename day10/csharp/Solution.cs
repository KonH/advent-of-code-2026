using System.Numerics;

namespace AoC2026.Day10;

/// <summary>One maze: its rows plus the robot ('@') and shelter ('S') positions.</summary>
public sealed record Region(string[] Rows, (int R, int C)[] Robots, (int R, int C)[] Shelters);

/// <summary>One robot's connected component: Moves[tile][dir] -> tile, the robot starts on tile 0, Goal[tile] for shelters.</summary>
public sealed record Maze(int[][] Moves, bool[] Goal);

/// <summary>
/// Day 10: Icy Expanse.
/// Part 1: the cheapest way to bring one robot to one shelter is its shortest path (BFS); a region then needs the
/// cheapest one-to-one assignment of robots to shelters, a dynamic programme over subsets of used shelters.
/// Part 2 (broadcast): every robot is alone in its walled-off maze, so a region is a product of small deterministic
/// automata. A* searches the joint state with the admissible heuristic "max over all robot pairs of the exact
/// remaining distance of that pair alone", precomputed by reverse BFS over each pair's product state space.
/// </summary>
public static class Solution
{
    private const int Inf = int.MaxValue;

    public static Region[] Parse(string text) =>
        text.Replace("\r", "").Trim().Split("\n\n").Select(ParseRegion).ToArray();

    private static Region ParseRegion(string block)
    {
        var rows = block.Split('\n').Select(l => l.TrimEnd()).Where(l => l.Length > 0).ToArray();
        (int, int)[] Tiles(char want) =>
            rows.SelectMany((row, r) => row.Select((ch, c) => (ch, r, c)))
                .Where(t => t.ch == want).Select(t => (t.r, t.c)).ToArray();
        return new Region(rows, Tiles('@'), Tiles('S'));
    }

    /// <summary>Moves from <paramref name="start"/> to every tile (<see cref="Inf"/> if unreachable).</summary>
    private static int[][] Bfs(string[] rows, (int R, int C) start)
    {
        var dist = rows.Select(row => Enumerable.Repeat(Inf, row.Length).ToArray()).ToArray();
        dist[start.R][start.C] = 0;
        var queue = new Queue<(int R, int C)>();
        queue.Enqueue(start);
        while (queue.TryDequeue(out var p))
        {
            ReadOnlySpan<(int R, int C)> next = [(p.R - 1, p.C), (p.R + 1, p.C), (p.R, p.C - 1), (p.R, p.C + 1)];
            foreach (var (r, c) in next)
            {
                if (r < 0 || r >= rows.Length || c < 0 || c >= rows[r].Length || rows[r][c] == '#' || dist[r][c] != Inf)
                    continue;
                dist[r][c] = dist[p.R][p.C] + 1;
                queue.Enqueue((r, c));
            }
        }
        return dist;
    }

    /// <summary>Minimum total cost of giving every robot (row) its own shelter (column).</summary>
    private static long MinAssignment(int[][] cost, int shelters)
    {
        var best = new long[1 << shelters];
        Array.Fill(best, long.MaxValue);
        best[0] = 0;
        var result = long.MaxValue;
        for (var mask = 0; mask < best.Length; mask++)
        {
            if (best[mask] == long.MaxValue) continue;
            var i = BitOperations.PopCount((uint)mask);
            if (i == cost.Length)
            {
                result = Math.Min(result, best[mask]);
                continue;
            }
            for (var j = 0; j < shelters; j++)
            {
                if ((mask >> j & 1) != 0 || cost[i][j] == Inf) continue;
                ref var next = ref best[mask | 1 << j];
                next = Math.Min(next, best[mask] + cost[i][j]);
            }
        }
        return result;
    }

    /// <summary>Fewest instructions that bring every robot of a region into its own shelter.</summary>
    public static long RegionCost(Region region)
    {
        var cost = region.Robots
            .Select(robot => Bfs(region.Rows, robot))
            .Select(dist => region.Shelters.Select(s => dist[s.R][s.C]).ToArray())
            .ToArray();
        return MinAssignment(cost, region.Shelters.Length);
    }

    public static long Part1(Region[] input) => input.Aggregate(1L, (acc, region) => acc * RegionCost(region));

    private static readonly (int R, int C)[] Dirs = [(-1, 0), (1, 0), (0, -1), (0, 1)];

    /// <summary>Splits a region into the components of its robots (each robot must be alone in its component).</summary>
    public static List<Maze> Mazes(Region region)
    {
        var rows = region.Rows;
        bool Open((int R, int C) p) =>
            p.R >= 0 && p.R < rows.Length && p.C >= 0 && p.C < rows[p.R].Length && rows[p.R][p.C] != '#';
        var shelters = region.Shelters.ToHashSet();
        var owned = new HashSet<(int, int)>();
        var result = new List<Maze>();
        foreach (var robot in region.Robots)
        {
            if (!owned.Add(robot)) throw new InvalidOperationException("two robots share one maze");
            var tiles = new List<(int R, int C)> { robot };
            var index = new Dictionary<(int, int), int> { [robot] = 0 };
            for (var q = 0; q < tiles.Count; q++)
                foreach (var (dr, dc) in Dirs)
                {
                    var n = (tiles[q].R + dr, tiles[q].C + dc);
                    if (Open(n) && index.TryAdd(n, tiles.Count))
                    {
                        owned.Add(n);
                        tiles.Add(n);
                    }
                }
            var moves = tiles.Select((t, i) => Dirs.Select(d => index.GetValueOrDefault((t.R + d.R, t.C + d.C), i)).ToArray())
                .ToArray();
            result.Add(new Maze(moves, tiles.Select(shelters.Contains).ToArray()));
        }
        return result;
    }

    /// <summary>Exact broadcast distance to a joint goal for robots a and b alone, per state x * b.Count + y.</summary>
    public static int[] PairDistances(Maze a, Maze b)
    {
        static List<int>[][] Preds(Maze m)
        {
            var p = Enumerable.Range(0, 4).Select(_ => m.Moves.Select(_ => new List<int>()).ToArray()).ToArray();
            for (var t = 0; t < m.Moves.Length; t++)
                for (var d = 0; d < 4; d++) p[d][m.Moves[t][d]].Add(t);
            return p;
        }
        var (pa, pb, nb) = (Preds(a), Preds(b), b.Moves.Length);
        var dist = new int[a.Moves.Length * nb];
        Array.Fill(dist, Inf);
        var queue = new Queue<(int X, int Y)>();
        for (var x = 0; x < a.Moves.Length; x++)
            for (var y = 0; y < nb; y++)
                if (a.Goal[x] && b.Goal[y])
                {
                    dist[x * nb + y] = 0;
                    queue.Enqueue((x, y));
                }
        while (queue.TryDequeue(out var s))
        {
            var nd = dist[s.X * nb + s.Y] + 1;
            for (var d = 0; d < 4; d++)
                foreach (var px in pa[d][s.X])
                    foreach (var py in pb[d][s.Y])
                        if (dist[px * nb + py] == Inf)
                        {
                            dist[px * nb + py] = nd;
                            queue.Enqueue((px, py));
                        }
        }
        return dist;
    }

    private sealed record PairTable(int I, int J, int Nb, int[] Dist);

    /// <summary>Fewest broadcast instructions after which every robot of a region sits in a shelter.</summary>
    public static long BroadcastCost(Region region)
    {
        var ms = Mazes(region);
        if (ms.Count == 0) return 0;
        var pairs = (from i in Enumerable.Range(0, ms.Count)
                     from j in Enumerable.Range(i + 1, ms.Count - i - 1)
                     select new PairTable(i, j, ms[j].Moves.Length, PairDistances(ms[i], ms[j]))).ToList();
        if (pairs.Count == 0) // a single robot: pair it with itself
            pairs.Add(new PairTable(0, 0, ms[0].Moves.Length, PairDistances(ms[0], ms[0])));
        // a joint state is one tile index per robot, stored as the chars of a string (value equality and hashing)
        int H(string s) => pairs.Max(p => p.Dist[s[p.I] * p.Nb + s[p.J]]);
        var start = new string('\0', ms.Count);
        var best = new Dictionary<string, int> { [start] = 0 };
        var open = new PriorityQueue<(string State, int G), int>();
        open.Enqueue((start, 0), H(start));
        var next = new char[ms.Count];
        while (open.TryDequeue(out var node, out _))
        {
            var (state, g) = node;
            if (g > best[state]) continue;
            if (ms.Select((m, i) => m.Goal[state[i]]).All(x => x)) return g;
            for (var d = 0; d < 4; d++)
            {
                for (var i = 0; i < ms.Count; i++) next[i] = (char)ms[i].Moves[state[i]][d];
                var key = new string(next);
                if (best.TryGetValue(key, out var old) && old <= g + 1) continue;
                var h = H(key);
                if (h == Inf) continue;
                best[key] = g + 1;
                open.Enqueue((key, g + 1), g + 1 + h);
            }
        }
        throw new InvalidOperationException("the robots can never all be in shelters at once");
    }

    public static long Part2(Region[] input) => input.Aggregate(1L, (acc, region) => acc * BroadcastCost(region));
}
