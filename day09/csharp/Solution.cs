
namespace AoC2026.Day09;

/// <summary>
/// Grid with a one-tile border of obstructions, stored flat (row-major, stride = width + 2).
/// <see cref="Known"/> holds the port mask of tiles given in the input (bit 0 = N, 1 = E, 2 = S, 3 = W), 0 for '.'.
/// </summary>
public sealed class Board
{
    public int Height { get; }
    public int Width { get; }
    public int Stride { get; }
    public byte[] Obst { get; }
    public byte[] Known { get; }

    public Board(string[] rows)
    {
        Height = rows.Length;
        Width = rows[0].Length;
        Stride = Width + 2;
        var n = Stride * (Height + 2);
        Obst = new byte[n];
        Array.Fill(Obst, (byte)1);
        Known = new byte[n];
        for (var r = 0; r < Height; r++)
            for (var c = 0; c < Width; c++)
            {
                var ch = rows[r][c];
                if (ch == '#') continue;
                var i = (r + 1) * Stride + c + 1;
                Obst[i] = 0;
                Known[i] = Solution.PortMask(ch);
            }
    }
}

/// <summary>
/// Day 9: Peaceful Parlor. Every trace connects in exactly two of the four directions and connections are mutual, so
/// each side of each trace tile has an edge state: connected, not connected or unknown. Local rules (mirroring across
/// shared edges, and the degree rule "exactly two connections") are propagated with a work queue until stable; tiles
/// whose four sides are decided then have a known shape.
/// </summary>
public static class Solution
{
    private const byte All = 0b1111;

    public static byte PortMask(char ch) => ch switch
    {
        '|' => 0b0101,
        '-' => 0b1010,
        'F' => 0b0110,
        '7' => 0b1100,
        'L' => 0b0011,
        'J' => 0b1001,
        _ => 0,
    };

    /// <summary>Base print time of the shape with this port mask (0 if the mask is not a shape).</summary>
    private static long Cost(byte mask) => mask switch
    {
        0b0101 => 2,   // |
        0b1010 => 3,   // -
        0b0110 => 5,   // F
        0b1100 => 7,   // 7
        0b0011 => 11,  // L
        0b1001 => 13,  // J
        _ => 0,
    };

    public static Board Parse(string text) =>
        new(text.Split('\n', StringSplitOptions.RemoveEmptyEntries | StringSplitOptions.TrimEntries));

    /// <summary>Propagate the edge states; returns (yes, no) masks per padded cell.</summary>
    public static (byte[] Yes, byte[] No) Deduce(Board b)
    {
        int stride = b.Stride, n = b.Obst.Length;
        var obst = b.Obst;
        var yes = new byte[n];
        var no = new byte[n];
        ReadOnlySpan<int> dirs = [-stride, 1, stride, -1];
        ReadOnlySpan<byte> opp = [4, 8, 1, 2];
        var queue = new Queue<int>();
        var queued = new bool[n];
        for (var i = 0; i < n; i++)
        {
            if (obst[i] != 0) continue;
            var k = b.Known[i];
            byte blocked = 0;
            for (var d = 0; d < 4; d++)
                if (obst[i + dirs[d]] != 0) blocked |= (byte)(1 << d);
            yes[i] = k;
            no[i] = (byte)(blocked | (k != 0 ? All ^ k : 0));
            queue.Enqueue(i);
            queued[i] = true;
        }
        while (queue.TryDequeue(out var i))
        {
            queued[i] = false;
            int y = yes[i], m = no[i];
            for (var d = 0; d < 4; d++)
            {
                var j = i + dirs[d];
                if (obst[j] != 0) continue;
                int bit = 1 << d, obit = opp[d];
                var changed = false;
                if ((y & bit) != 0 && (yes[j] & obit) == 0) { yes[j] |= (byte)obit; changed = true; }
                if ((m & bit) != 0 && (no[j] & obit) == 0) { no[j] |= (byte)obit; changed = true; }
                if (changed && !queued[j]) { queued[j] = true; queue.Enqueue(j); }
            }
            var poss = All & ~m;
            if (y != poss && System.Numerics.BitOperations.PopCount((uint)poss) == 2) y = poss;
            if (m != (All ^ y) && System.Numerics.BitOperations.PopCount((uint)y) == 2) m = All ^ y;
            if (y != yes[i] || m != no[i])
            {
                yes[i] = (byte)y;
                no[i] = (byte)m;
                if (!queued[i]) { queued[i] = true; queue.Enqueue(i); }
            }
        }
        return (yes, no);
    }

    public static long Part1(Board b)
    {
        var (yes, no) = Deduce(b);
        long total = 0;
        for (var r = 0; r < b.Height; r++)
        {
            var rowBase = (r + 1) * b.Stride + 1;
            for (var c = 0; c < b.Width; c++)
            {
                var i = rowBase + c;
                if (b.Obst[i] != 0) continue;
                if ((yes[i] | no[i]) == All) total += Cost(yes[i]) * (1 + r + 1000L * c);
            }
        }
        return total;
    }

    public static long Part2(Board b) => new LoopSearch(b).Solve();
}

/// <summary>
/// Part 2: all traces form one single closed loop. Depth-first search over the edges left undecided by the local
/// rules (fixed order, "connected" tried first); a union-find with undo rejects every connected edge that closes a
/// cycle unless the cycle contains every trace tile.
/// </summary>
internal sealed class LoopSearch
{
    private const byte All = 0b1111;
    private readonly Board b;
    private readonly int[] dirs;
    private static readonly int[] Opp = [2, 3, 0, 1];
    private readonly byte[] yes, no, queued;
    private readonly List<int> queue = new();
    private int head;
    private readonly List<(int Cell, byte Yes, byte No)> trail = new();
    private readonly int[] parent, size;
    private readonly List<(int Child, int ParentSize)> ufTrail = new();
    private readonly List<(int Row, int Col, int Index)> cells = new();

    public LoopSearch(Board b)
    {
        this.b = b;
        int n = b.Obst.Length;
        dirs = [-b.Stride, 1, b.Stride, -1];
        yes = new byte[n];
        no = new byte[n];
        queued = new byte[n];
        parent = new int[n];
        size = new int[n];
        for (var i = 0; i < n; i++) { parent[i] = i; size[i] = 1; }
        for (var r = 0; r < b.Height; r++)
        {
            var rowBase = (r + 1) * b.Stride + 1;
            for (var c = 0; c < b.Width; c++)
                if (b.Obst[rowBase + c] == 0) cells.Add((r, c, rowBase + c));
        }
    }

    private void Push(int i)
    {
        if (b.Obst[i] == 0 && queued[i] == 0) { queued[i] = 1; queue.Add(i); }
    }

    private int Find(int a)
    {
        while (parent[a] != a) a = parent[a];
        return a;
    }

    /// <summary>Sets side d of cell i and the opposite side of its neighbour to 1 = connected / 2 = not connected.</summary>
    private bool SetSide(int i, int d, int value)
    {
        var j = i + dirs[d];
        var od = Opp[d];
        var newly = ((yes[i] | no[i]) & (1 << d)) == 0;
        Span<int> cs = [i, j];
        Span<int> bs = [d, od];
        for (var t = 0; t < 2; t++)
        {
            int cell = cs[t], bit = 1 << bs[t];
            int y = yes[cell], m = no[cell];
            if (((y | m) & bit) != 0)
            {
                if (((value == 1 ? y : m) & bit) != 0) continue;
                return false;
            }
            trail.Add((cell, (byte)y, (byte)m));
            if (value == 1) yes[cell] = (byte)(y | bit); else no[cell] = (byte)(m | bit);
        }
        if (value == 1 && newly && !Union(i, j)) return false;
        Push(i);
        Push(j);
        return true;
    }

    private bool Union(int a, int b)
    {
        a = Find(a);
        b = Find(b);
        if (a == b)
        {
            if (size[a] != cells.Count) return false; // closed loop that does not contain every trace
            ufTrail.Add((-1, -1));
            return true;
        }
        if (size[a] < size[b]) (a, b) = (b, a);
        ufTrail.Add((b, size[a]));
        parent[b] = a;
        size[a] += size[b];
        return true;
    }

    private bool Propagate()
    {
        var obst = b.Obst;
        while (head < queue.Count)
        {
            var i = queue[head++];
            queued[i] = 0;
            for (var d = 0; d < 4; d++)
            {
                var j = i + dirs[d];
                if (obst[j] != 0) continue;
                int bit = 1 << d, obit = 1 << Opp[d];
                if ((yes[i] & bit) != 0 && (yes[j] & obit) == 0 && !SetSide(j, Opp[d], 1)) return false;
                if ((no[i] & bit) != 0 && (no[j] & obit) == 0 && !SetSide(j, Opp[d], 2)) return false;
            }
            int y = yes[i], m = no[i];
            if (Pop(y) > 2 || Pop(All & ~(y | m)) + Pop(y) < 2) return false;
            var poss = All & ~m;
            if (y != poss && Pop(poss) == 2)
            {
                for (var d = 0; d < 4; d++)
                    if ((poss & (1 << d)) != 0 && (y & (1 << d)) == 0 && !SetSide(i, d, 1)) return false;
                y = yes[i];
            }
            if (m != (All ^ y) && Pop(y) == 2)
            {
                for (var d = 0; d < 4; d++)
                    if ((y & (1 << d)) == 0 && (m & (1 << d)) == 0 && !SetSide(i, d, 2)) return false;
            }
        }
        return true;
    }

    private static int Pop(int x) => System.Numerics.BitOperations.PopCount((uint)(x & 0b1111));

    private (int, int, int) Snapshot() => (trail.Count, ufTrail.Count, head);

    private void Rollback((int T, int U, int H) snap)
    {
        while (trail.Count > snap.T)
        {
            var (cell, y, m) = trail[^1];
            trail.RemoveAt(trail.Count - 1);
            yes[cell] = y;
            no[cell] = m;
        }
        while (ufTrail.Count > snap.U)
        {
            var (child, ps) = ufTrail[^1];
            ufTrail.RemoveAt(ufTrail.Count - 1);
            if (child >= 0)
            {
                var a = parent[child];
                parent[child] = child;
                size[a] = ps;
            }
        }
        queue.Clear();
        head = 0;
        Array.Clear(queued);
    }

    private bool Initial()
    {
        var obst = b.Obst;
        foreach (var (_, _, i) in cells)
        {
            var k = b.Known[i];
            for (var d = 0; d < 4; d++)
            {
                if (obst[i + dirs[d]] != 0) { if (!SetSide(i, d, 2)) return false; }
                else if (k != 0) { if (!SetSide(i, d, ((k & (1 << d)) != 0 ? 1 : 2))) return false; }
            }
        }
        return Propagate();
    }

    private bool Search(List<(int Cell, int Dir)> edges, int pos, ref long total, ref int count)
    {
        while (pos < edges.Count && ((yes[edges[pos].Cell] | no[edges[pos].Cell]) & (1 << edges[pos].Dir)) != 0) pos++;
        if (pos == edges.Count)
        {
            count++;
            total += PrintTime();
            return true;
        }
        var (i, d) = edges[pos];
        for (var value = 1; value <= 2; value++)
        {
            var snap = Snapshot();
            if (SetSide(i, d, value) && Propagate()) Search(edges, pos + 1, ref total, ref count);
            Rollback(snap);
        }
        return true;
    }

    private long PrintTime()
    {
        long total = 0;
        foreach (var (r, c, i) in cells) total += Cost(yes[i]) * (1 + r + 1000L * c);
        return total;
    }

    private static long Cost(byte mask) => mask switch
    {
        0b0101 => 2, 0b1010 => 3, 0b0110 => 5, 0b1100 => 7, 0b0011 => 11, 0b1001 => 13, _ => 0,
    };

    public long Solve()
    {
        if (!Initial()) return 0;
        var edges = new List<(int, int)>();
        foreach (var (_, _, i) in cells)
            for (var d = 1; d <= 2; d++)
                if (((yes[i] | no[i]) & (1 << d)) == 0) edges.Add((i, d));
        long total = 0;
        var count = 0;
        Search(edges, 0, ref total, ref count);
        return total;
    }
}
