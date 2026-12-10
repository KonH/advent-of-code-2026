using System.Numerics;
using System.Runtime.CompilerServices;

namespace AoC2026.Day10;

/// <summary>One region: a flat grid with a one-tile wall border (stride = width + 2).</summary>
public sealed class Region
{
    public int Stride;
    public byte[] Open = [];
    public byte[] Shelter = [];
    public int[] Robots = [];
}

/// <summary>
/// Day 10 (optimized set), the Rust/C++ design.
/// Part 1: every robot sits alone in its own walled-off maze, so the robot -> shelter assignment falls apart into one
/// choice per maze: a branch-free BFS to the nearest shelter of the component (validated; a region where two robots
/// share a component uses the general subset DP).
/// Part 2: A* over the joint state (one tile per robot packed into a 64-bit key) with a bucket queue, an
/// open-addressing hash table and stronger pair bounds than the baseline: exact pair distances from a layered reverse
/// BFS with one <c>ulong</c> bit set per tile when one maze fits a 64-tile bounding box, otherwise (tree mazes with
/// one shelter) the shortest common supersequence of the two robots' remaining paths from a bit-parallel LCS. Only
/// the 16 pairs with the largest bound at the start are kept.
/// </summary>
public static class Solution
{
    private const ushort None = 0xFFFF;
    private const int MaxPairs = 16;

    // ------------------------------------------------------------------------------------------ parse

    public static Region[] Parse(ReadOnlySpan<byte> data)
    {
        var regions = new List<Region>();
        var rows = new List<(int Start, int Len)>();
        var pos = 0;
        while (pos <= data.Length)
        {
            var nl = data[pos..].IndexOf((byte)'\n');
            var end = nl < 0 ? data.Length : pos + nl;
            var len = end - pos;
            while (len > 0 && data[pos + len - 1] is (byte)'\r' or (byte)' ') len--;
            if (len == 0) { AddRegion(regions, data, rows); rows.Clear(); }
            else rows.Add((pos, len));
            pos = end + 1;
        }
        AddRegion(regions, data, rows);
        return regions.ToArray();
    }

    private static void AddRegion(List<Region> regions, ReadOnlySpan<byte> data, List<(int Start, int Len)> rows)
    {
        if (rows.Count == 0) return;
        var width = 0;
        foreach (var (_, len) in rows) width = Math.Max(width, len);
        var stride = width + 2;
        var n = stride * (rows.Count + 2);
        var open = new byte[n];
        var shelter = new byte[n];
        var robots = new List<int>();
        for (var y = 0; y < rows.Count; y++)
        {
            var row = data.Slice(rows[y].Start, rows[y].Len);
            var b = (y + 1) * stride + 1;
            for (var x = 0; x < row.Length; x++)
            {
                var ch = row[x];
                open[b + x] = (byte)(ch != '#' ? 1 : 0);
                shelter[b + x] = (byte)(ch == 'S' ? 1 : 0);
                if (ch == '@') robots.Add(b + x);
            }
        }
        regions.Add(new Region { Stride = stride, Open = open, Shelter = shelter, Robots = robots.ToArray() });
    }

    // ------------------------------------------------------------------------------------------ part 1

    /// <summary>General path: BFS distances of every robot and the minimum assignment over subsets of shelters.</summary>
    public static long RegionCostGeneric(Region r)
    {
        int[] delta = [-r.Stride, r.Stride, -1, 1];
        var shelters = new List<int>();
        for (var i = 0; i < r.Shelter.Length; i++) if (r.Shelter[i] != 0) shelters.Add(i);
        var k = r.Robots.Length;
        var s = shelters.Count;
        var cost = new long[k, s];
        var dist = new int[r.Open.Length];
        var q = new int[r.Open.Length];
        for (var ri = 0; ri < k; ri++)
        {
            Array.Fill(dist, -1);
            dist[r.Robots[ri]] = 0;
            q[0] = r.Robots[ri];
            int h = 0, t = 1;
            while (h < t)
            {
                var c = q[h++];
                foreach (var d in delta)
                {
                    var nb = c + d;
                    if (r.Open[nb] != 0 && dist[nb] < 0) { dist[nb] = dist[c] + 1; q[t++] = nb; }
                }
            }
            for (var j = 0; j < s; j++) cost[ri, j] = dist[shelters[j]];
        }
        var best = new long[1 << s];
        Array.Fill(best, long.MaxValue);
        best[0] = 0;
        var result = long.MaxValue;
        for (var m = 0; m < best.Length; m++)
        {
            if (best[m] == long.MaxValue) continue;
            var i = BitOperations.PopCount((uint)m);
            if (i == k) { result = Math.Min(result, best[m]); continue; }
            for (var j = 0; j < s; j++)
                if ((m >> j & 1) == 0 && cost[i, j] >= 0)
                    best[m | 1 << j] = Math.Min(best[m | 1 << j], best[m] + cost[i, j]);
        }
        return result;
    }

    /// <summary>Fast path: one full branch-free BFS per robot (walls pre-marked as seen); a robot found already seen
    /// shares its component with an earlier robot and sends the region to the general path.</summary>
    public static long RegionCost(Region r)
    {
        var s = r.Stride;
        var n = r.Open.Length;
        var seen = new byte[n];
        for (var i = 0; i < n; i++) seen[i] = (byte)(r.Open[i] ^ 1);
        var queue = new int[n + 4];
        var shelter = r.Shelter;
        long total = 0;
        foreach (var robot in r.Robots)
        {
            if (seen[robot] != 0) return RegionCostGeneric(r);
            seen[robot] = 1;
            queue[0] = robot;
            int head = 0, tail = 1;
            long nearest = -1, depth = 0;
            while (head < tail)
            {
                var end = tail;
                while (head < end)
                {
                    var c = queue[head++];
                    if (nearest < 0 && shelter[c] != 0) nearest = depth;
                    queue[tail] = c - s; tail += seen[c - s] ^ 1; seen[c - s] = 1;
                    queue[tail] = c + s; tail += seen[c + s] ^ 1; seen[c + s] = 1;
                    queue[tail] = c - 1; tail += seen[c - 1] ^ 1; seen[c - 1] = 1;
                    queue[tail] = c + 1; tail += seen[c + 1] ^ 1; seen[c + 1] = 1;
                }
                depth++;
            }
            if (nearest < 0) return RegionCostGeneric(r);
            total += nearest;
        }
        return total;
    }

    public static long Part1(Region[] input)
    {
        long p = 1;
        foreach (var r in input) p *= RegionCost(r);
        return p;
    }

    // ------------------------------------------------------------------------------------------ mazes

    private sealed class Maze
    {
        public int N, Start;
        public bool ScsOk, BoxOk;
        public ushort[] Mv = [];   // Mv[x * 4 + d]
        public ushort[] D1 = [];   // distance to the nearest shelter; tiles numbered in BFS order from the shelters
        public byte[] Bit = [];
        public ulong Cells, Goals;
        public readonly ulong[] Can = new ulong[4];
        public readonly int[] Delta = new int[4];
        public byte[] Rev = [];
        public ushort[] JLen = [];
    }

    /// <summary>Mazes of all robots in BFS order from the shelters (parents first); null if two robots share one.</summary>
    private static Maze[]? BuildMazes(Region r)
    {
        int[] delta = [-r.Stride, r.Stride, -1, 1];
        var owner = new int[r.Open.Length];
        Array.Fill(owner, -1);
        var loc = new int[r.Open.Length];
        Array.Fill(loc, -1);
        var outp = new Maze[r.Robots.Length];
        var comp = new List<int>();
        var order = new List<int>();
        var par = new List<int>();
        var pdir = new List<byte>();
        for (var k = 0; k < r.Robots.Length; k++)
        {
            var robot = r.Robots[k];
            if (owner[robot] >= 0) return null;
            comp.Clear(); comp.Add(robot); owner[robot] = k;
            order.Clear();
            var edges2 = 0;
            for (var h = 0; h < comp.Count; h++)
            {
                var c = comp[h];
                if (r.Shelter[c] != 0) order.Add(c);
                foreach (var d in delta)
                {
                    var nb = c + d;
                    edges2 += r.Open[nb];
                    if (r.Open[nb] != 0 && owner[nb] < 0) { owner[nb] = k; comp.Add(nb); }
                }
            }
            if (order.Count == 0) throw new InvalidOperationException("a robot cannot reach any shelter");
            var n = comp.Count;
            if (n > 0xFFFF) return null;
            var m = new Maze { N = n, ScsOk = order.Count == 1 && edges2 / 2 + 1 == n, D1 = new ushort[n] };
            par.Clear(); pdir.Clear();
            for (var i = 0; i < order.Count; i++) { loc[order[i]] = i; par.Add(-1); pdir.Add(0); }
            for (var h = 0; h < order.Count; h++)
            {
                var c = order[h];
                for (var d = 0; d < 4; d++)
                {
                    var nb = c + delta[d];
                    if (r.Open[nb] == 0 || loc[nb] >= 0) continue;
                    var y = order.Count;
                    loc[nb] = y;
                    order.Add(nb);
                    m.D1[y] = (ushort)(m.D1[h] + 1);
                    par.Add(h);
                    pdir.Add((byte)(d ^ 1));
                }
            }
            m.Start = loc[robot];
            m.Mv = new ushort[4 * n];
            for (var x = 0; x < n; x++)
                for (var d = 0; d < 4; d++)
                {
                    var nb = order[x] + delta[d];
                    m.Mv[x * 4 + d] = (ushort)(r.Open[nb] != 0 ? loc[nb] : x);
                }
            if (n <= 64)
            {
                int minR = int.MaxValue, maxR = 0, minC = int.MaxValue, maxC = 0;
                foreach (var c in order)
                {
                    minR = Math.Min(minR, c / r.Stride); maxR = Math.Max(maxR, c / r.Stride);
                    minC = Math.Min(minC, c % r.Stride); maxC = Math.Max(maxC, c % r.Stride);
                }
                int bw = maxC - minC + 1, bh = maxR - minR + 1;
                if (bw * bh <= 64)
                {
                    m.BoxOk = true;
                    m.Delta[0] = -bw; m.Delta[1] = bw; m.Delta[2] = -1; m.Delta[3] = 1;
                    m.Bit = new byte[n];
                    for (var x = 0; x < n; x++)
                    {
                        var c = order[x];
                        m.Bit[x] = (byte)((c / r.Stride - minR) * bw + c % r.Stride - minC);
                        var b = 1UL << m.Bit[x];
                        m.Cells |= b;
                        if (m.D1[x] == 0) m.Goals |= b;
                        for (var d = 0; d < 4; d++) if (m.Mv[x * 4 + d] != x) m.Can[d] |= b;
                    }
                }
            }
            if (m.ScsOk)
            {
                m.Rev = new byte[m.D1[m.Start]];
                var onPath = new bool[n];
                for (var c = m.Start; c >= 0; c = par[c])
                {
                    onPath[c] = true;
                    if (m.D1[c] > 0) m.Rev[m.D1[c] - 1] = pdir[c];
                }
                m.JLen = new ushort[n];
                for (var x = 0; x < n; x++) m.JLen[x] = onPath[x] ? m.D1[x] : m.JLen[par[x]];
            }
            foreach (var c in order) loc[c] = -1;
            outp[k] = m;
        }
        return outp;
    }

    // ------------------------------------------------------------------------------------------ pair bounds

    /// <summary>Exact pair distances, table[x * 64 + b.Bit[y]], by a layered reverse BFS with one ulong of b
    /// positions per a tile (a predecessor step is a shift plus two masks).</summary>
    private static ushort[] ExactPair(Maze a, Maze b)
    {
        var dist = new ushort[a.N * 64];
        Array.Fill(dist, None);
        var seen = new ulong[a.N];
        var front = new ulong[a.N];
        var next = new ulong[a.N];
        for (var x = 0; x < a.N && a.D1[x] == 0; x++) { seen[x] = b.Goals; front[x] = b.Goals; }
        Span<ulong> stay = stackalloc ulong[4];
        for (var d = 0; d < 4; d++) stay[d] = b.Cells & ~b.Can[d];
        ushort level = 0;
        while (true)
        {
            for (var x = 0; x < a.N; x++)
                for (var m = front[x]; m != 0; m &= m - 1)
                    dist[x * 64 + BitOperations.TrailingZeroCount(m)] = level;
            Array.Clear(next);
            for (var d = 0; d < 4; d++)
            {
                int sh = b.Delta[d];
                ulong can = b.Can[d], st = stay[d];
                var mv = a.Mv;
                if (sh > 0)
                    for (var px = 0; px < a.N; px++) { var m = front[mv[px * 4 + d]]; next[px] |= ((m >> sh) & can) | (m & st); }
                else
                    for (var px = 0; px < a.N; px++) { var m = front[mv[px * 4 + d]]; next[px] |= ((m << -sh) & can) | (m & st); }
            }
            ulong any = 0;
            for (var x = 0; x < a.N; x++) { next[x] &= ~seen[x]; seen[x] |= next[x]; any |= next[x]; }
            if (any == 0) return dist;
            (front, next) = (next, front);
            level++;
        }
    }

    /// <summary>Bit-parallel LCS (Allison-Dix) of b's reversed path against every prefix of a's; Zeros[t * (W + 1) + k]
    /// counts zero bits of row t below word k, so lcs(t, len) = zero bits of row t below bit len.</summary>
    private sealed class PathScs
    {
        public readonly int Words;
        public readonly ulong[] Rows;
        public readonly ushort[] Zeros;

        public PathScs(Maze a, Maze b)
        {
            Words = b.Rev.Length / 64 + 1;
            var w = Words;
            var matches = new ulong[4 * w];
            for (var j = 0; j < b.Rev.Length; j++) matches[b.Rev[j] * w + (j >> 6)] |= 1UL << (j & 63);
            var na = a.Rev.Length;
            Rows = new ulong[(na + 1) * w];
            Array.Fill(Rows, ulong.MaxValue);
            Zeros = new ushort[(na + 1) * (w + 1)];
            for (var t = 0; t <= na; t++)
            {
                if (t > 0)
                {
                    var prev = (t - 1) * w;
                    var mt = a.Rev[t - 1] * w;
                    ulong carry = 0;
                    for (var k = 0; k < w; k++)
                    {
                        var p = Rows[prev + k];
                        var u = p & matches[mt + k];
                        var s1 = p + u;
                        var c1 = s1 < p ? 1UL : 0UL;
                        var s2 = s1 + carry;
                        var c2 = s2 < s1 ? 1UL : 0UL;
                        carry = c1 | c2;
                        Rows[t * w + k] = s2 | (p & ~u);
                    }
                }
                var z = t * (w + 1);
                for (var k = 0; k < w; k++)
                    Zeros[z + k + 1] = (ushort)(Zeros[z + k] + BitOperations.PopCount(~Rows[t * w + k]));
            }
        }

        [MethodImpl(MethodImplOptions.AggressiveInlining)]
        public int Lcs(int t, int len)
        {
            int k = len >> 6, rem = len & 63;
            int b = Zeros[t * (Words + 1) + k];
            return rem == 0 ? b : b + BitOperations.PopCount(~Rows[t * Words + k] & ((1UL << rem) - 1));
        }
    }

    private sealed class Pair
    {
        public int I, J;
        public ushort[]? Exact;
        public PathScs? Scs;
    }

    // ------------------------------------------------------------------------------------------ A*

    /// <summary>Fewest broadcast instructions after which every robot of the region sits in a shelter.</summary>
    public static long BroadcastCost(Region r)
    {
        var ms = BuildMazes(r);
        if (ms is null) return BroadcastCostGeneric(r);
        var k = ms.Length;
        if (k == 0) return 0;
        if (k > 64) return BroadcastCostGeneric(r);
        var shift = new int[k];
        var field = new ulong[k];
        var bits = 0;
        for (var i = 0; i < k; i++)
        {
            var w = Math.Max(1, 32 - BitOperations.LeadingZeroCount((uint)(ms[i].N - 1)));
            shift[i] = bits;
            field[i] = (1UL << w) - 1;
            bits += w;
        }
        if (bits > 64) return BroadcastCostGeneric(r);

        var pairs = new List<Pair>();
        for (var i = 0; i < k; i++)
            for (var j = i + 1; j < k; j++)
            {
                if (ms[i].BoxOk || ms[j].BoxOk)
                {
                    var (a, b) = !ms[j].BoxOk || (ms[i].BoxOk && ms[i].N > ms[j].N) ? (j, i) : (i, j);
                    pairs.Add(new Pair { I = a, J = b, Exact = ExactPair(ms[a], ms[b]) });
                }
                else if (ms[i].ScsOk && ms[j].ScsOk)
                    pairs.Add(new Pair { I = i, J = j, Scs = new PathScs(ms[i], ms[j]) });
            }

        int PairBound(Pair p, int x, int y)
        {
            var b = ms[p.J];
            if (p.Exact is { } t)
            {
                var v = t[x * 64 + b.Bit[y]];
                return v == None ? -1 : v;
            }
            var a = ms[p.I];
            int la = a.JLen[x], lb = b.JLen[y];
            return Math.Max(la + lb - p.Scs!.Lcs(la, lb), Math.Max(a.D1[x], b.D1[y]));
        }

        if (pairs.Count > MaxPairs)
        {
            // the strongest pairs at the start prune almost as well as all of them, at a fraction of the cost per state
            pairs = pairs.Select((p, q) => (V: -PairBound(p, ms[p.I].Start, ms[p.J].Start), Q: q, P: p))
                .OrderBy(t => t.V).ThenBy(t => t.Q).Take(MaxPairs).Select(t => t.P).ToList();
        }
        var pairArr = pairs.ToArray();
        var covered = new bool[k];
        foreach (var p in pairArr) { covered[p.I] = true; covered[p.J] = true; }
        var singles = covered.Contains(false);

        var pos = new int[k];
        var next = new int[k];

        int H(int[] s)
        {
            var best = 0;
            if (singles)
                for (var i = 0; i < k; i++) best = Math.Max(best, ms[i].D1[s[i]]);
            foreach (var p in pairArr)
            {
                var v = PairBound(p, s[p.I], s[p.J]);
                if (v < 0) return -1;
                best = Math.Max(best, v);
            }
            return best;
        }

        for (var i = 0; i < k; i++) pos[i] = ms[i].Start;
        var h0 = H(pos);
        if (h0 < 0) throw new InvalidOperationException("the robots can never all be in shelters at once");
        ulong startKey = 0;
        for (var i = 0; i < k; i++) startKey |= (ulong)pos[i] << shift[i];

        var cells = 0;
        foreach (var m in ms) cells += m.N;
        var log = Math.Clamp(32 - BitOperations.LeadingZeroCount((uint)(cells * 64)), 10, 16);
        var table = new StateTable(log);
        table.Insert(startKey, 0);
        // bucket queue over f - h0 (LIFO inside a bucket); children never go below the parent's bucket (pathmax)
        var buckets = new List<Stack<(ulong Key, uint G)>>();
        for (var i = 0; i < 64; i++) buckets.Add(new Stack<(ulong, uint)>());
        buckets[0].Push((startKey, 0));
        Span<ulong> keys = stackalloc ulong[4];
        for (var f = 0; f < buckets.Count; f++)
        {
            var bucket = buckets[f];
            while (bucket.TryPop(out var item))
            {
                var (key, g) = item;
                if (table.Get(key) < g) continue;
                var done = true;
                for (var i = 0; i < k; i++)
                {
                    pos[i] = (int)((key >> shift[i]) & field[i]);
                    done &= ms[i].D1[pos[i]] == 0;
                }
                if (done) return g;
                var g1 = g + 1;
                keys.Clear();
                for (var i = 0; i < k; i++)
                {
                    var mv = ms[i].Mv;
                    var b4 = pos[i] * 4;
                    var sh = shift[i];
                    keys[0] |= (ulong)mv[b4] << sh;
                    keys[1] |= (ulong)mv[b4 + 1] << sh;
                    keys[2] |= (ulong)mv[b4 + 2] << sh;
                    keys[3] |= (ulong)mv[b4 + 3] << sh;
                }
                for (var d = 0; d < 4; d++)
                {
                    var nkey = keys[d];
                    var slot = table.Find(nkey);
                    var old = table.G[slot];
                    if (old != StateTable.Empty && old <= g1) continue;
                    for (var i = 0; i < k; i++) next[i] = ms[i].Mv[pos[i] * 4 + d];
                    var hv = H(next);
                    if (hv < 0) continue;
                    if (old == StateTable.Empty) slot = table.Claim(nkey, slot);
                    table.G[slot] = g1;
                    var fb = Math.Max(f, (int)g1 + hv - h0);
                    while (fb >= buckets.Count) buckets.Add(new Stack<(ulong, uint)>());
                    buckets[fb].Push((nkey, g1));
                }
            }
        }
        throw new InvalidOperationException("the robots can never all be in shelters at once");
    }

    /// <summary>Open addressing, 64-bit key -> g (g == Empty marks an empty slot).</summary>
    private sealed class StateTable
    {
        public const uint Empty = uint.MaxValue;
        public ulong[] Keys;
        public uint[] G;
        private int _mask, _shift, _size;

        public StateTable(int log)
        {
            Keys = new ulong[1 << log];
            G = new uint[1 << log];
            Array.Fill(G, Empty);
            _mask = (1 << log) - 1;
            _shift = 64 - log;
        }

        [MethodImpl(MethodImplOptions.AggressiveInlining)]
        public int Find(ulong key)
        {
            var i = (int)((key * 0x9E3779B97F4A7C15UL) >> _shift);
            while (G[i] != Empty && Keys[i] != key) i = (i + 1) & _mask;
            return i;
        }

        public uint Get(ulong key) => G[Find(key)];

        public void Insert(ulong key, uint g) { var s = Claim(key, Find(key)); G[s] = g; }

        /// <summary>Marks the empty slot found for key as used (growing first if needed) and returns its index.</summary>
        public int Claim(ulong key, int slot)
        {
            if (2 * (_size + 1) > _mask + 1)
            {
                var (oldK, oldG) = (Keys, G);
                var log = 64 - _shift + 2;
                Keys = new ulong[1 << log];
                G = new uint[1 << log];
                Array.Fill(G, Empty);
                _mask = (1 << log) - 1;
                _shift = 64 - log;
                for (var i = 0; i < oldK.Length; i++)
                    if (oldG[i] != Empty) { var s = Find(oldK[i]); Keys[s] = oldK[i]; G[s] = oldG[i]; }
                slot = Find(key);
            }
            _size++;
            Keys[slot] = key;
            return slot;
        }
    }

    /// <summary>General path (more than 64 key bits): array states, single-robot bound; two robots in one maze are
    /// rejected like in the baseline.</summary>
    public static long BroadcastCostGeneric(Region r)
    {
        var ms = BuildMazes(r) ?? throw new InvalidOperationException("two robots share one maze");
        int H(ushort[] s) { var b = 0; for (var i = 0; i < s.Length; i++) b = Math.Max(b, ms[i].D1[s[i]]); return b; }
        var start = ms.Select(m => (ushort)m.Start).ToArray();
        var cmp = new StateComparer();
        var best = new Dictionary<ushort[], int>(cmp) { [start] = 0 };
        var buckets = new List<Stack<(ushort[], int)>>();
        void Push(int fb, ushort[] s, int g) { while (fb >= buckets.Count) buckets.Add(new()); buckets[fb].Push((s, g)); }
        Push(H(start), start, 0);
        for (var f = 0; f < buckets.Count; f++)
            while (buckets[f].TryPop(out var item))
            {
                var (s, g) = item;
                if (best[s] < g) continue;
                if (H(s) == 0) return g;
                for (var d = 0; d < 4; d++)
                {
                    var n = new ushort[s.Length];
                    for (var i = 0; i < s.Length; i++) n[i] = ms[i].Mv[s[i] * 4 + d];
                    if (best.TryGetValue(n, out var old) && old <= g + 1) continue;
                    best[n] = g + 1;
                    Push(g + 1 + H(n), n, g + 1);
                }
            }
        throw new InvalidOperationException("the robots can never all be in shelters at once");
    }

    private sealed class StateComparer : IEqualityComparer<ushort[]>
    {
        public bool Equals(ushort[]? x, ushort[]? y) => x.AsSpan().SequenceEqual(y);
        public int GetHashCode(ushort[] s) { var h = new HashCode(); foreach (var v in s) h.Add(v); return h.ToHashCode(); }
    }

    public static long Part2(Region[] input)
    {
        long p = 1;
        foreach (var r in input) p *= BroadcastCost(r);
        return p;
    }
}
