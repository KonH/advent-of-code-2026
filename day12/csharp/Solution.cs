namespace AoC2026.Day12;

/// <summary>Door sides, in the order used by every 4x4 distance matrix.</summary>
public enum Side { Top, Bottom, Left, Right }

/// <summary>One room type: its recursive grid of room names and its mundane wall diagram.</summary>
public sealed record Room(string[] Names, string[] Walls);

/// <summary>
/// Day 12: Unfathomable Workshop. The map is room "T" expanded recursively eight times and then built from mundane
/// rooms, each with one door in the middle of every wall. A recursively expanded block also has its doors exactly in
/// the middle of its sides, so every room type gets a 4x4 door-to-door distance matrix per level: level 0 by BFS inside
/// the mundane diagram, level k by Dijkstra over the n x n grid of sub-blocks (node = sub-block + side) using the
/// level k-1 matrices plus one step per doorway. The answer is the root's left -> right distance after 1 + 8 levels.
/// </summary>
public static class Solution
{
    public const long Inf = long.MaxValue / 4;
    public const char Root = 'T';
    public const int Expansions = 8;

    /// <summary>Row step, column step and the neighbour's facing side for a door on each side.</summary>
    private static readonly (int Di, int Dj, Side Facing)[] Step =
        [(-1, 0, Side.Bottom), (1, 0, Side.Top), (0, -1, Side.Right), (0, 1, Side.Left)];

    public static Dictionary<char, Room> Parse(string text)
    {
        var rooms = new Dictionary<char, Room>();
        char? name = null;
        var grid = new List<string>();
        foreach (var raw in text.Split('\n').Append("Room \"?\":"))
        {
            var line = raw.Trim();
            if (line.StartsWith("Room \""))
            {
                if (name is char c) rooms[c] = new Room([.. grid[..(grid.Count / 2)]], [.. grid[(grid.Count / 2)..]]);
                (name, grid) = (line[6], []);
            }
            else if (line.Length > 0) grid.Add(line);
        }
        return rooms;
    }

    private static (int Y, int X)[] DoorCells(int n) => [(0, n / 2), (n - 1, n / 2), (n / 2, 0), (n / 2, n - 1)];

    /// <summary>BFS from every door cell of a mundane diagram.</summary>
    public static long[,] MundaneDistances(string[] walls)
    {
        var n = walls.Length;
        var doors = DoorCells(n);
        var result = new long[4, 4];
        for (var a = 0; a < 4; a++)
        {
            var dist = new long[n, n];
            foreach (var (y, x) in Enumerable.Range(0, n * n).Select(k => (k / n, k % n))) dist[y, x] = Inf;
            dist[doors[a].Y, doors[a].X] = 0;
            var queue = new Queue<(int Y, int X)>([doors[a]]);
            while (queue.TryDequeue(out var c))
            {
                foreach (var (y, x) in new[] { (c.Y + 1, c.X), (c.Y - 1, c.X), (c.Y, c.X + 1), (c.Y, c.X - 1) })
                {
                    if (y is < 0 || y >= n || x < 0 || x >= n || walls[y][x] != '.' || dist[y, x] != Inf) continue;
                    dist[y, x] = dist[c.Y, c.X] + 1;
                    queue.Enqueue((y, x));
                }
            }
            for (var b = 0; b < 4; b++) result[a, b] = dist[doors[b].Y, doors[b].X];
        }
        return result;
    }

    /// <summary>Door matrix of a block whose sub-blocks have the matrices in <paramref name="dist"/>.</summary>
    public static long[,] Expand(string[] names, Dictionary<char, long[,]> dist)
    {
        int n = names.Length, m = n / 2;
        (int I, int J, Side S)[] entry = [(0, m, Side.Top), (n - 1, m, Side.Bottom), (m, 0, Side.Left), (m, n - 1, Side.Right)];
        var result = new long[4, 4];
        var best = new long[n, n, 4];
        var queue = new PriorityQueue<(int I, int J, Side S), long>();
        for (var a = 0; a < 4; a++)
        {
            foreach (var k in Enumerable.Range(0, n * n * 4)) best[k / (4 * n), k / 4 % n, k % 4] = Inf;
            var (si, sj, ss) = entry[a];
            best[si, sj, (int)ss] = 0;
            queue.Enqueue(entry[a], 0);
            while (queue.TryDequeue(out var node, out var d))
            {
                var (i, j, side) = node;
                if (d > best[i, j, (int)side]) continue;
                var inner = dist[names[i][j]];
                for (var other = 0; other < 4; other++)
                    if (other != (int)side && inner[(int)side, other] < Inf)
                        Relax(i, j, (Side)other, d + inner[(int)side, other]);
                var (di, dj, facing) = Step[(int)side];
                if (i + di is >= 0 && i + di < n && j + dj >= 0 && j + dj < n) Relax(i + di, j + dj, facing, d + 1);
            }
            for (var b = 0; b < 4; b++) result[a, b] = best[entry[b].I, entry[b].J, (int)entry[b].S];
        }
        return result;

        void Relax(int i, int j, Side s, long d)
        {
            if (d >= best[i, j, (int)s]) return;
            best[i, j, (int)s] = d;
            queue.Enqueue((i, j, s), d);
        }
    }

    /// <summary>Fewest steps across the map after the given number of recursive expansions (-1 if impossible).</summary>
    public static long Solve(Dictionary<char, Room> rooms, int expansions)
    {
        var dist = rooms.ToDictionary(r => r.Key, r => MundaneDistances(r.Value.Walls));
        for (var level = 0; level <= expansions; level++) // +1: the root itself is deployed in recursive mode
            dist = rooms.ToDictionary(r => r.Key, r => Expand(r.Value.Names, dist));
        var answer = dist[Root][(int)Side.Left, (int)Side.Right];
        return answer < Inf ? answer : -1;
    }

    public static long Part1(Dictionary<char, Room> rooms) => Solve(rooms, Expansions);

    /// <summary>Day 12 has no second puzzle: the last star is awarded for collecting all the others.</summary>
    public static long Part2(Dictionary<char, Room> rooms) => 0;
}
