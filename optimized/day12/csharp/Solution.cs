// Day 12: Unfathomable Workshop (optimized set).
//
// Same model as the baseline: every room type gets a symmetric 4x4 door-to-door distance matrix per level (level 0
// by BFS in the mundane diagram, level k from the level k-1 matrices over the n x n grid of sub-blocks). Level k is
// computed differently:
//
//  1. Structure once, weights per level. Which door pairs of a sub-block are connected (a 6-bit pattern per room)
//     does not depend on the distances, so each room's graph is built once per pattern: one node per doorway between
//     neighbouring sub-blocks ("door point") plus the block's four doors, an edge per connected door pair of a
//     sub-block (weight = matrix entry + 1 for the step through the next doorway; one too many per path, subtracted
//     at the end). Outer doorways other than the middle ones are dropped (triangle inequality), dead ends are peeled
//     off, chains of degree-2 door points become single edges whose weight is a sum of matrix entries.
//  2. Shortest-path trees are reused: Dijkstra runs only when there is no tree yet or the old tree fails its
//     certificate (distances recomputed along the tree with the new weights, every non-tree edge checked both ways).
//  3. Symmetry: only sources Top, Bottom, Left run, only for connected pairs; the top level needs only root
//     Left -> Right; rooms not used below the root are skipped.
using System.Numerics;

namespace AoC2026.Day12;

/// <summary>All room types in flat arrays: room r's grid of room indices is Names[r*n*n..], its mundane diagram
/// Open[r*n*n..] (1 = floor); Root = index of room 'T' (-1 if missing).</summary>
public sealed record Input(int Rooms, int N, int Root, byte[] Names, byte[] Open);

public static class Solution
{
    public const long Inf = long.MaxValue / 4;
    public const int Expansions = 8;

    private static ReadOnlySpan<sbyte> PairTab => [-1, 0, 1, 2, 0, -1, 3, 4, 1, 3, -1, 5, 2, 4, 5, -1];
    private static int Pair(int a, int b) => PairTab[a * 4 + b];
    private static readonly int[] Di = [-1, 1, 0, 0], Dj = [0, 0, -1, 1], Facing = [1, 0, 3, 2];

    private static bool IsSpace(byte c) => c == ' ' || c == '\r' || c == '\t';

    public static Input Parse(ReadOnlySpan<byte> data)
    {
        // pass 1: room headers and line spans
        var names = new byte[64];
        var starts = new List<int>(64);  // index into lineStart of each room's first line
        var lineStart = new List<int>(2048);
        var lineLen = new List<int>(2048);
        var rooms = 0;
        for (var p = 0; p < data.Length;)
        {
            var nl = data[p..].IndexOf((byte)'\n');
            var e = nl < 0 ? data.Length : p + nl;
            int a = p, b = e;
            while (a < b && IsSpace(data[a])) a++;
            while (b > a && IsSpace(data[b - 1])) b--;
            var line = data[a..b];
            if (line.Length >= 7 && line.StartsWith("Room \""u8))
            {
                if (rooms == names.Length) Array.Resize(ref names, rooms * 2);
                names[rooms++] = line[6];
                starts.Add(lineStart.Count);
            }
            else if (line.Length > 0 && rooms > 0)
            {
                lineStart.Add(a);
                lineLen.Add(b - a);
            }
            p = e + 1;
        }
        if (rooms == 0) return new Input(0, 0, -1, [], []);
        starts.Add(lineStart.Count);
        var n = (starts[1] - starts[0]) / 2;
        var nn = n * n;
        Span<int> index = stackalloc int[256];
        index.Fill(-1);
        for (var r = 0; r < rooms; r++) index[names[r]] = r;
        var gridNames = new byte[rooms * nn];
        var open = new byte[rooms * nn];
        for (var r = 0; r < rooms; r++)
        {
            if (starts[r + 1] - starts[r] != 2 * n) throw new FormatException("rooms of different sizes");
            for (var i = 0; i < n; i++)
            {
                int l1 = starts[r] + i, l2 = starts[r] + n + i;
                if (lineLen[l1] != n || lineLen[l2] != n) throw new FormatException("non-square room");
                var nameLine = data.Slice(lineStart[l1], n);
                var wallLine = data.Slice(lineStart[l2], n);
                var o = r * nn + i * n;
                for (var j = 0; j < n; j++)
                {
                    var q = index[nameLine[j]];
                    if (q < 0) throw new FormatException("unknown room name");
                    gridNames[o + j] = (byte)q;
                    open[o + j] = wallLine[j] == '.' ? (byte)1 : (byte)0;
                }
            }
        }
        return new Input(rooms, n, index['T'], gridNames, open);
    }

    private sealed class Tree
    {
        public bool Valid;
        public int Count, NonTreeCount;
        public int[] OrdV = [], OrdP = [], OrdE = [], NonTree = [];  // Dijkstra order (without the source)
    }

    private sealed class Graph
    {
        public bool Built;
        public byte[] Pat = [];
        public int Junctions, Edges, TermCount;
        public readonly int[] Term = new int[4], Comp = new int[4];
        public byte OutPattern;
        public int[] Eu = [], Ev = [], Toff = [], Aoff = [], Anb = [], Aed = [];
        public short[] Terms = [];
        public long[] Pre = [], W = [];
        public readonly Tree[] Trees = [new(), new(), new()];
    }

    private sealed class Solver
    {
        private readonly Input _in;
        private readonly int _n, _nn, _d;
        private readonly int[] _termDp = new int[4];
        private readonly byte[][] _distinct;
        private readonly Graph[] _graphs;
        private readonly int[] _nb, _dpOf, _jid, _stack, _jnode, _compOf;
        private readonly short[] _nt;
        private readonly byte[] _cnt, _isTerm, _dead;
        private readonly sbyte[] _deg;
        private readonly int[] _eu, _ev, _toff;
        private readonly short[] _terms;
        private long[] _dist = new long[64];
        private int[] _par = new int[64], _ped = new int[64];
        private byte[] _isTree = new byte[64];
        private ulong[] _heap = new ulong[64];

        public Solver(Input input)
        {
            _in = input;
            _n = input.N;
            _nn = _n * _n;
            int n = _n, nn = _nn, rc = input.Rooms;
            _distinct = new byte[rc][];
            var seen = new bool[rc];
            var buf = new byte[rc];
            for (var r = 0; r < rc; r++)
            {
                Array.Clear(seen);
                var k = 0;
                foreach (var q in input.Names.AsSpan(r * nn, nn))
                    if (!seen[q]) { seen[q] = true; buf[k++] = q; }
                _distinct[r] = buf.AsSpan(0, k).ToArray();
            }
            _graphs = new Graph[rc];
            for (var r = 0; r < rc; r++) _graphs[r] = new Graph();
            int h = n * (n - 1), m = n / 2;
            _d = 2 * h + 4;
            for (var t = 0; t < 4; t++) _termDp[t] = 2 * h + t;
            _dpOf = new int[4 * nn];
            for (var i = 0; i < n; i++)
                for (var j = 0; j < n; j++)
                {
                    var c = i * n + j;
                    _dpOf[c * 4] = i > 0 ? h + (i - 1) * n + j : j == m ? _termDp[0] : -1;
                    _dpOf[c * 4 + 1] = i < n - 1 ? h + i * n + j : j == m ? _termDp[1] : -1;
                    _dpOf[c * 4 + 2] = j > 0 ? i * (n - 1) + j - 1 : i == m ? _termDp[2] : -1;
                    _dpOf[c * 4 + 3] = j < n - 1 ? i * (n - 1) + j : i == m ? _termDp[3] : -1;
                }
            var d = _d;
            _nb = new int[6 * d];
            _nt = new short[6 * d];
            _cnt = new byte[d];
            _isTerm = new byte[d];
            foreach (var t in _termDp) _isTerm[t] = 1;
            _dead = new byte[d];
            _deg = new sbyte[d];
            _jid = new int[d];
            _stack = new int[8 * d];
            _jnode = new int[d];
            _compOf = new int[d];
            _eu = new int[3 * d];
            _ev = new int[3 * d];
            _toff = new int[3 * d + 1];
            _terms = new short[3 * d];
        }

        /// <summary>Level 0: BFS in the mundane diagram from doors Top, Bottom, Left (targets &gt; source).</summary>
        private byte Mundane(int r, Span<long> w)
        {
            int n = _n, nn = _nn, s = n + 2, m = n / 2;
            Span<byte> open = s * s <= 4096 ? stackalloc byte[s * s] : new byte[s * s];
            open.Clear();
            var o = _in.Open.AsSpan(r * nn, nn);
            for (var i = 0; i < n; i++) o.Slice(i * n, n).CopyTo(open.Slice((i + 1) * s + 1, n));
            Span<int> door = [s + m + 1, n * s + m + 1, (m + 1) * s + 1, (m + 1) * s + n];
            Span<int> off = [-s, s, -1, 1];
            var d = new int[s * s];
            var q = new int[s * s];
            byte pattern = 0;
            w.Fill(Inf);
            for (var a = 0; a < 3; a++)
            {
                d.AsSpan().Fill(-1);
                var left = 3 - a;
                d[door[a]] = 0;
                int qh = 0, qt = 1;
                q[0] = door[a];
                while (qh < qt && left > 0)
                {
                    var v = q[qh++];
                    for (var b = a + 1; b < 4; b++)
                    {
                        var p = Pair(a, b);
                        if (door[b] == v && w[p] == Inf) { w[p] = d[v]; pattern |= (byte)(1 << p); left--; }
                    }
                    for (var k = 0; k < 4; k++)
                    {
                        var u = v + off[k];
                        if (open[u] != 0 && d[u] < 0) { d[u] = d[v] + 1; q[qt++] = u; }
                    }
                }
            }
            return pattern;
        }

        private void Build(int r, byte[] pat)
        {
            int nn = _nn, d = _d;
            var names = _in.Names.AsSpan(r * nn, nn);
            int[] nb = _nb, dpOf = _dpOf, jid = _jid, stack = _stack, jnode = _jnode, compOf = _compOf;
            short[] nt = _nt;
            byte[] cnt = _cnt, dead = _dead, isTerm = _isTerm;
            sbyte[] deg = _deg;
            Array.Clear(cnt);
            for (var c = 0; c < nn; c++)
            {
                int bits = pat[names[c]], bas = names[c] * 6;
                if (bits == 0) continue;
                for (var a = 0; a < 4; a++)
                    for (var b = a + 1; b < 4; b++)
                    {
                        int p = Pair(a, b), x = dpOf[c * 4 + a], y = dpOf[c * 4 + b];
                        if (((bits >> p) & 1) != 0 && x >= 0 && y >= 0)
                        {
                            nb[6 * x + cnt[x]] = y; nt[6 * x + cnt[x]++] = (short)(bas + p);
                            nb[6 * y + cnt[y]] = x; nt[6 * y + cnt[y]++] = (short)(bas + p);
                        }
                    }
            }
            // peel dead ends (degree <= 1, not a door of the block)
            var sp = 0;
            for (var v = 0; v < d; v++)
            {
                deg[v] = (sbyte)cnt[v]; dead[v] = 0; jid[v] = -1;
                if (cnt[v] <= 1 && isTerm[v] == 0) stack[sp++] = v;
            }
            while (sp > 0)
            {
                var v = stack[--sp];
                if (dead[v] != 0) continue;
                dead[v] = 1;
                for (var k = 0; k < cnt[v]; k++)
                {
                    var u = nb[6 * v + k];
                    if (dead[u] == 0 && --deg[u] <= 1 && isTerm[u] == 0) stack[sp++] = u;
                }
            }
            // walk the chains outward from the doors: junctions get ids in order of discovery, every chain becomes
            // one edge, components are labelled by the first door reaching them; chain interiors are marked (-2) so
            // each chain is walked once, a direct junction-junction edge is recorded from its lower-id end
            int[] eu = _eu, ev = _ev, toff = _toff;
            short[] terms = _terms;
            int ne = 0, nterm = 0, nj = 0;
            toff[0] = 0;
            for (var t = 0; t < 4; t++)
            {
                var td = _termDp[t];
                if (jid[td] >= 0) continue;
                jid[td] = nj; compOf[nj] = t; jnode[nj++] = td;
                for (var qi = nj - 1; qi < nj; qi++)
                {
                    int un = jnode[qi], ju = qi;
                    for (var k0 = 0; k0 < cnt[un]; k0++)
                    {
                        var cur = nb[6 * un + k0];
                        if (dead[cur] != 0 || jid[cur] == -2) continue;
                        var mark = nterm;
                        terms[nterm++] = nt[6 * un + k0];
                        var prev = un;
                        var interior = false;
                        while (jid[cur] == -1 && deg[cur] == 2 && isTerm[cur] == 0)
                        {
                            jid[cur] = -2; interior = true;
                            var k = 0;
                            while (dead[nb[6 * cur + k]] != 0 || nb[6 * cur + k] == prev) k++;
                            terms[nterm++] = nt[6 * cur + k];
                            prev = cur; cur = nb[6 * cur + k];
                        }
                        if (jid[cur] < 0) { jid[cur] = nj; compOf[nj] = t; jnode[nj++] = cur; }
                        var jw = jid[cur];
                        if (jw != ju && (interior || ju < jw)) { eu[ne] = ju; ev[ne] = jw; toff[++ne] = nterm; }
                        else nterm = mark;
                    }
                }
            }
            var g = _graphs[r];
            g.Junctions = nj; g.Edges = ne; g.TermCount = nterm;
            for (var t = 0; t < 4; t++) { g.Term[t] = jid[_termDp[t]]; g.Comp[t] = compOf[g.Term[t]]; }
            g.OutPattern = 0;
            for (var a = 0; a < 4; a++)
                for (var b = a + 1; b < 4; b++)
                    if (g.Comp[a] == g.Comp[b]) g.OutPattern |= (byte)(1 << Pair(a, b));
            g.Eu = eu.AsSpan(0, ne).ToArray();
            g.Ev = ev.AsSpan(0, ne).ToArray();
            g.Toff = toff.AsSpan(0, ne + 1).ToArray();
            g.Terms = terms.AsSpan(0, nterm).ToArray();
            g.Pre = new long[nterm + 1];
            g.W = new long[ne];
            var aoff = new int[nj + 1];
            for (var e = 0; e < ne; e++) { aoff[eu[e] + 1]++; aoff[ev[e] + 1]++; }
            for (var v = 0; v < nj; v++) aoff[v + 1] += aoff[v];
            var anb = new int[2 * ne];
            var aed = new int[2 * ne];
            var fill = aoff.AsSpan(0, nj).ToArray();
            for (var e = 0; e < ne; e++)
            {
                anb[fill[eu[e]]] = ev[e]; aed[fill[eu[e]]++] = e;
                anb[fill[ev[e]]] = eu[e]; aed[fill[ev[e]]++] = e;
            }
            g.Aoff = aoff; g.Anb = anb; g.Aed = aed;
            foreach (var t in g.Trees) t.Valid = false;
            var dl = _distinct[r];
            if (g.Pat.Length != dl.Length) g.Pat = new byte[dl.Length];
            for (var i = 0; i < dl.Length; i++) g.Pat[i] = pat[dl[i]];
            g.Built = true;
        }

        private void EnsureScratch(int j, int e)
        {
            if (_dist.Length < j) { _dist = new long[j]; _par = new int[j]; _ped = new int[j]; }
            if (_isTree.Length < e) _isTree = new byte[e];
            if (_heap.Length < 2 * e + 2) _heap = new ulong[2 * e + 2];
        }

        /// <summary>Dijkstra over the contracted graph, recording the shortest-path tree. Heap keys pack
        /// (distance &lt;&lt; bits | node) when the total edge weight allows it, else a PriorityQueue is used.</summary>
        private void Dijkstra(Graph g, int s, Tree t, long totalWeight)
        {
            int j = g.Junctions, e = g.Edges;
            EnsureScratch(j, e);
            long[] dist = _dist, w = g.W;
            int[] par = _par, ped = _ped, aoff = g.Aoff, anb = g.Anb, aed = g.Aed;
            dist.AsSpan(0, j).Fill(Inf);
            if (t.OrdV.Length < j) { t.OrdV = new int[j]; t.OrdP = new int[j]; t.OrdE = new int[j]; }
            if (t.NonTree.Length < e) t.NonTree = new int[e];
            int[] ordV = t.OrdV, ordP = t.OrdP, ordE = t.OrdE;
            var cnt = 0;
            var src = g.Term[s];
            dist[src] = 0;
            var nbits = 32 - BitOperations.LeadingZeroCount((uint)j);
            if (totalWeight < 1L << (62 - nbits))
            {
                var h = _heap;
                var size = 0;
                var mask = (1UL << nbits) - 1;
                h[size++] = (ulong)src;
                while (size > 0)
                {
                    ulong top = h[0], last = h[--size];
                    var i = 0;
                    for (;;)
                    {
                        var c = 2 * i + 1;
                        if (c >= size) break;
                        if (c + 1 < size && h[c + 1] < h[c]) c++;
                        if (h[c] >= last) break;
                        h[i] = h[c];
                        i = c;
                    }
                    h[i] = last;
                    var v = (int)(top & mask);
                    var d = (long)(top >> nbits);
                    if (d != dist[v]) continue;
                    if (v != src) { ordV[cnt] = v; ordP[cnt] = par[v]; ordE[cnt++] = ped[v]; }
                    for (var k = aoff[v]; k < aoff[v + 1]; k++)
                    {
                        int u = anb[k], ed = aed[k];
                        var nd = d + w[ed];
                        if (nd >= dist[u]) continue;
                        dist[u] = nd; par[u] = v; ped[u] = ed;
                        var key = (ulong)nd << nbits | (uint)u;
                        var x = size++;
                        while (x > 0)
                        {
                            var p = (x - 1) >> 1;
                            if (h[p] <= key) break;
                            h[x] = h[p];
                            x = p;
                        }
                        h[x] = key;
                    }
                }
            }
            else
            {
                var pq = new PriorityQueue<int, long>();
                pq.Enqueue(src, 0);
                while (pq.TryDequeue(out var v, out var d))
                {
                    if (d != dist[v]) continue;
                    if (v != src) { ordV[cnt] = v; ordP[cnt] = par[v]; ordE[cnt++] = ped[v]; }
                    for (var k = aoff[v]; k < aoff[v + 1]; k++)
                    {
                        int u = anb[k], ed = aed[k];
                        var nd = d + w[ed];
                        if (nd >= dist[u]) continue;
                        dist[u] = nd; par[u] = v; ped[u] = ed;
                        pq.Enqueue(u, nd);
                    }
                }
            }
            t.Count = cnt;
            var isTree = _isTree;
            Array.Clear(isTree, 0, e);
            for (var i = 0; i < cnt; i++) isTree[ordE[i]] = 1;
            var nt = 0;
            for (var i = 0; i < e; i++)
                if (isTree[i] == 0 && dist[g.Eu[i]] < Inf) t.NonTree[nt++] = i;
            t.NonTreeCount = nt;
            t.Valid = true;
        }

        /// <summary>Distances from door s along the stored tree; false if the certificate fails.</summary>
        private bool EvalTree(Graph g, int s, Tree t)
        {
            long[] d = _dist, w = g.W;
            d[g.Term[s]] = 0;
            int[] ordV = t.OrdV, ordP = t.OrdP, ordE = t.OrdE, nonTree = t.NonTree, eu = g.Eu, ev = g.Ev;
            for (var i = 0; i < t.Count; i++) d[ordV[i]] = d[ordP[i]] + w[ordE[i]];
            var ok = true;
            for (var i = 0; i < t.NonTreeCount; i++)
            {
                var e = nonTree[i];
                long a = d[eu[e]], b = d[ev[e]], x = w[e];
                ok &= (a + x >= b) & (b + x >= a);
            }
            return ok;
        }

        private byte Expand(int r, long[] w1, byte[] pprev, Span<long> outW, int srcMask)
        {
            var g = _graphs[r];
            var same = g.Built;
            if (same)
            {
                var dl = _distinct[r];
                for (var i = 0; i < dl.Length; i++)
                    if (g.Pat[i] != pprev[dl[i]]) { same = false; break; }
            }
            if (!same) Build(r, pprev);
            // edge weights: gather (matrix entry + 1) of every hop, prefix-sum, difference per chain
            long[] pre = g.Pre, w = g.W;
            short[] terms = g.Terms;
            int[] toff = g.Toff;
            long acc = 0;
            pre[0] = 0;
            for (var k = 0; k < g.TermCount; k++) { acc += w1[terms[k]]; pre[k + 1] = acc; }
            for (var e = 0; e < g.Edges; e++) w[e] = pre[toff[e + 1]] - pre[toff[e]];
            EnsureScratch(g.Junctions, g.Edges);
            outW.Fill(Inf);
            for (var s = 0; s < 3; s++)
            {
                if (((srcMask >> s) & 1) == 0) continue;
                var any = false;
                for (var t = s + 1; t < 4; t++) any |= g.Comp[t] == g.Comp[s];
                if (!any) continue;
                var tr = g.Trees[s];
                if (!tr.Valid || !EvalTree(g, s, tr)) Dijkstra(g, s, tr, acc);
                for (var t = s + 1; t < 4; t++)
                    if (g.Comp[t] == g.Comp[s]) outW[Pair(s, t)] = _dist[g.Term[t]] - 1;
            }
            return g.OutPattern;
        }

        public long Run(int expansions)
        {
            int rc = _in.Rooms, root = _in.Root, levels = expansions + 1;
            var need = new bool[levels + 1, rc];
            need[levels, root] = true;
            for (var k = levels; k > 0; k--)
                for (var r = 0; r < rc; r++)
                    if (need[k, r])
                        foreach (var q in _distinct[r]) need[k - 1, q] = true;
            long[] wa = new long[6 * rc], wb = new long[6 * rc], w1 = new long[6 * rc];
            byte[] pa = new byte[rc], pb = new byte[rc];
            wa.AsSpan().Fill(Inf);
            wb.AsSpan().Fill(Inf);
            for (var r = 0; r < rc; r++)
                if (need[0, r]) pa[r] = Mundane(r, wa.AsSpan(6 * r, 6));
            for (var k = 1; k <= levels; k++)
            {
                var mask = k == levels ? 0b100 : 0b111;  // top level: only Left -> Right
                for (var i = 0; i < 6 * rc; i++) w1[i] = wa[i] + 1;
                for (var r = 0; r < rc; r++)
                    if (need[k, r]) pb[r] = Expand(r, w1, pa, wb.AsSpan(6 * r, 6), mask);
                (wa, wb) = (wb, wa);
                (pa, pb) = (pb, pa);
            }
            var dd = wa[6 * root + 5];
            return dd < Inf ? dd : -1;
        }
    }

    /// <summary>The baseline algorithm (Dijkstra over all 4n^2 (sub-block, side) nodes): reference for the tests and
    /// the fallback for inputs with a walled-up doorway.</summary>
    public static long SolveReference(Input input, int expansions)
    {
        if (input.Root < 0) return -1;
        int n = input.N, rc = input.Rooms, nn = n * n, m = n / 2;
        int[] doors = [m, (n - 1) * n + m, m * n, m * n + n - 1];
        var dist = new long[rc, 4, 4];
        for (var r = 0; r < rc; r++)
            for (var a = 0; a < 4; a++)
            {
                var d = new long[nn];
                Array.Fill(d, Inf);
                var q = new Queue<int>();
                d[doors[a]] = 0;
                q.Enqueue(doors[a]);
                while (q.TryDequeue(out var v))
                    for (var k = 0; k < 4; k++)
                    {
                        int i = v / n + Di[k], j = v % n + Dj[k];
                        if (i >= 0 && i < n && j >= 0 && j < n && input.Open[r * nn + i * n + j] != 0 && d[i * n + j] == Inf)
                        {
                            d[i * n + j] = d[v] + 1;
                            q.Enqueue(i * n + j);
                        }
                    }
                for (var b = 0; b < 4; b++) dist[r, a, b] = d[doors[b]];
            }
        int[] entry = [m * 4, ((n - 1) * n + m) * 4 + 1, m * n * 4 + 2, (m * n + n - 1) * 4 + 3];
        for (var level = 0; level <= expansions; level++)
        {
            var next = new long[rc, 4, 4];
            for (var r = 0; r < rc; r++)
                for (var a = 0; a < 4; a++)
                {
                    var best = new long[4 * nn];
                    Array.Fill(best, Inf);
                    var pq = new PriorityQueue<int, long>();
                    best[entry[a]] = 0;
                    pq.Enqueue(entry[a], 0);
                    while (pq.TryDequeue(out var v, out var d))
                    {
                        if (d > best[v]) continue;
                        int c = v / 4, side = v % 4, room = input.Names[r * nn + c];
                        for (var o = 0; o < 4; o++)
                            if (o != side && dist[room, side, o] < Inf && d + dist[room, side, o] < best[c * 4 + o])
                            {
                                best[c * 4 + o] = d + dist[room, side, o];
                                pq.Enqueue(c * 4 + o, best[c * 4 + o]);
                            }
                        int i = c / n + Di[side], j = c % n + Dj[side];
                        if (i >= 0 && i < n && j >= 0 && j < n)
                        {
                            var u = (i * n + j) * 4 + Facing[side];
                            if (d + 1 < best[u]) { best[u] = d + 1; pq.Enqueue(u, d + 1); }
                        }
                    }
                    for (var b = 0; b < 4; b++) next[r, a, b] = best[entry[b]];
                }
            dist = next;
        }
        var res = dist[input.Root, 2, 3];
        return res < Inf ? res : -1;
    }

    /// <summary>Fewest steps across the map after the given number of recursive expansions (-1 if none).</summary>
    public static long Solve(Input input, int expansions)
    {
        if (input.Root < 0 || input.N == 0) return -1;
        int n = input.N, nn = n * n, m = n / 2;
        int[] doors = [m, (n - 1) * n + m, m * n, m * n + n - 1];
        for (var r = 0; r < input.Rooms; r++)
            foreach (var d in doors)
                if (input.Open[r * nn + d] == 0) return SolveReference(input, expansions);
        return new Solver(input).Run(expansions);
    }

    public static long Part1(Input input) => Solve(input, Expansions);

    /// <summary>Day 12 has no second puzzle (the last star is awarded for all the others).</summary>
    public static long Part2(Input input) => 0;
}
