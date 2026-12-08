using System.Numerics;
using System.Runtime.CompilerServices;
using System.Runtime.InteropServices;
using System.Runtime.Intrinsics;
using System.Runtime.Intrinsics.X86;

namespace AoC2026.Day06;

/// <summary>Fixed-degree adjacency: neighbours of light id are Adj[4*id .. 4*id+3] (unused = None).</summary>
public sealed class Graph
{
    public required ushort[] Adj;
    public required ushort[] Deg;
    public int Lights;
}

public readonly record struct Anchor(int Id, long X, long Y);

/// <summary>
/// Day 6 (optimized set), same design as the C++ variant: separator bitmask (Vector512) + SWAR numbers into two
/// edge arrays, 4-slot adjacency rows without a duplicate test (a complete n x n grid has exactly 2n(n-1) distinct
/// wires, so a matching count proves there were none; otherwise a slow path dedupes). Part 1 walks the main
/// diagonal from a corner; part 2 rebuilds the grid row by row until the anchors and the target are placed.
/// </summary>
public static unsafe class Solution
{
    public const ushort None = 0xFFFF;
    public static readonly Anchor[] Anchors = [new(1, 47, 30), new(2, 29, 59), new(3, 56, 35)];
    public const int Target = 2026;

    [MethodImpl(MethodImplOptions.AggressiveInlining)]
    private static ulong Row(ushort* adj, int id) => *(ulong*)(adj + 4 * id);

    [MethodImpl(MethodImplOptions.AggressiveInlining)]
    private static bool RowHas(ulong row, uint v)
    {
        var x = row ^ (0x0001000100010001UL * v);
        return ((x - 0x0001000100010001UL) & ~x & 0x8000800080008000UL) != 0;
    }

    [MethodImpl(MethodImplOptions.AggressiveInlining)]
    private static ulong Separators(byte* p)
    {
        if (Vector512.IsHardwareAccelerated)
        {
            var v = Vector512.Load(p) - Vector512.Create((byte)'0');
            return Vector512.GreaterThan(v, Vector512.Create((byte)9)).ExtractMostSignificantBits();
        }
        var lo = Vector256.Load(p) - Vector256.Create((byte)'0');
        var hi = Vector256.Load(p + 32) - Vector256.Create((byte)'0');
        return Vector256.GreaterThan(lo, Vector256.Create((byte)9)).ExtractMostSignificantBits()
               | (ulong)Vector256.GreaterThan(hi, Vector256.Create((byte)9)).ExtractMostSignificantBits() << 32;
    }

    [MethodImpl(MethodImplOptions.AggressiveInlining)]
    private static uint Number(ulong w, int len)
    {
        var x = (w & 0x0F0F0F0F0F0F0F0FUL) & (~0UL << (64 - 8 * len));
        x = x * 10 + (x >> 8);
        x = ((x & 0x00FF00FF00FF00FFUL) * (1 + (100UL << 16))) >> 16;
        x = ((x & 0x0000FFFF0000FFFFUL) * (1 + (10000UL << 32))) >> 32;
        return (uint)x;
    }

    private static int Isqrt(int v)
    {
        var n = 0;
        while ((n + 1) * (n + 1) <= v) n++;
        return n;
    }

    public static Graph Parse(ReadOnlySpan<byte> data)
    {
        var n = data.Length;
        var ea = GC.AllocateUninitializedArray<ushort>(n / 2 + 2);
        var eb = GC.AllocateUninitializedArray<ushort>(n / 2 + 2);
        int edges = 0, prev = -1;
        uint head = 0, maxId = 0;
        byte* buf = stackalloc byte[64];
        fixed (byte* bp = data)
        fixed (ushort* pa = ea, pb = eb)
        {
            // one loop for the whole text; the last partial block is read from a '\n'-padded copy. Each separator
            // ends a number (all state in locals: no field reloads after the edge stores)
            for (int blk = 0; blk < n; blk += 64)
            {
                ulong m;
                if (blk + 64 <= n) m = Separators(bp + blk);
                else
                {
                    new Span<byte>(buf, 64).Fill((byte)'\n');
                    data[blk..].CopyTo(new Span<byte>(buf, 64));
                    m = Separators(buf) & ((1UL << (n - blk)) - 1);
                    if (n - blk < 64 && bp[n - 1] - (uint)'0' <= 9) m |= 1UL << (n - blk);  // virtual separator at the end
                }
                for (; m != 0; m &= m - 1)
                {
                    var sep = blk + BitOperations.TrailingZeroCount(m);
                    var len = sep - prev - 1;
                    prev = sep;
                    if (len == 0) continue;
                    if (len > 5) ThrowTooLarge();
                    ulong w;
                    if (sep >= 8) w = Unsafe.ReadUnaligned<ulong>(bp + sep - 8);
                    else
                    {
                        w = 0;
                        for (var i = 0; i < sep; i++) w |= (ulong)bp[i] << (8 * (8 - sep + i));
                    }
                    var v = Number(w, len);
                    var isHead = sep < n && bp[sep] == (byte)'-';
                    maxId = v > maxId ? v : maxId;
                    pa[edges] = (ushort)head;
                    pb[edges] = (ushort)v;
                    edges += isHead ? 0 : 1;
                    head = isHead ? v : head;
                }
            }
        }
        if (prev + 1 < n) throw new InvalidDataException("unterminated number");
        if (maxId >= None) throw new InvalidDataException("light id too large");

        var cap = (int)maxId + 1;
        var adj = GC.AllocateUninitializedArray<ushort>(cap * 4);
        adj.AsSpan().Fill(None);
        var deg = new ushort[cap];
        int over = 0, lights = 0;
        fixed (ushort* ad = adj, dg = deg, pa = ea, pb = eb)
        {
            for (var i = 0; i < edges; i++)
            {
                int a = pa[i], c = pb[i];
                int da = dg[a];
                ad[4 * a + (da & 3)] = (ushort)c;
                dg[a] = (ushort)(da + 1);
                int dc = dg[c];
                ad[4 * c + (dc & 3)] = (ushort)a;
                dg[c] = (ushort)(dc + 1);
                over |= da | dc;
            }
            for (var id = 0; id < cap; id++) lights += dg[id] != 0 ? 1 : 0;
            var side = Isqrt(lights);
            if (!(side * side == lights && over >> 2 == 0 && edges == 2 * side * Math.Max(side - 1, 0)))
            {
                // slow path: duplicate wires (or not a grid)
                adj.AsSpan().Fill(None);
                Array.Clear(deg);
                for (var i = 0; i < edges; i++)
                {
                    int a = pa[i], c = pb[i];
                    if (a == c || RowHas(Row(ad, a), (uint)c)) continue;
                    if (dg[a] >= 4 || dg[c] >= 4) throw new InvalidDataException("not a grid: more than 4 wires");
                    ad[4 * a + dg[a]++] = (ushort)c;
                    ad[4 * c + dg[c]++] = (ushort)a;
                }
            }
        }
        return new Graph { Adj = adj, Deg = deg, Lights = lights };
    }

    [MethodImpl(MethodImplOptions.NoInlining)]
    private static void ThrowTooLarge() => throw new InvalidDataException("light id too large");

    private static int FindCorner(Graph g)
    {
        var i = g.Deg.AsSpan().IndexOf((ushort)2);
        return i >= 0 ? i : throw new InvalidDataException("no corner");
    }

    private static int CommonExcept(ushort* adj, ushort* deg, int a, int b, int except)
    {
        var rb = Row(adj, b);
        for (var k = 0; k < deg[a]; k++)
        {
            int w = adj[4 * a + k];
            if (w != except && RowHas(rb, (uint)w)) return w;
        }
        throw new InvalidDataException("not a grid");
    }

    public static long Part1(Graph g)
    {
        var n = Isqrt(g.Lights);
        if (n * n != g.Lights || n % 2 == 0) throw new InvalidDataException("expected an odd square");
        if (n == 1) return g.Deg.AsSpan().IndexOfAnyExcept((ushort)0);
        fixed (ushort* adj = g.Adj, deg = g.Deg)
        {
            var p = FindCorner(g);
            var q = CommonExcept(adj, deg, adj[4 * p], adj[4 * p + 1], p);
            for (var step = 1; step < n / 2; step++)
            {
                int f0 = -1, f1 = -1;
                for (var i = 0; i < 4; i++)
                {
                    int w = adj[4 * q + i];
                    if (w != None && !RowHas(Row(adj, w), (uint)p))
                    {
                        if (f0 < 0) f0 = w; else f1 = w;
                    }
                }
                var next = CommonExcept(adj, deg, f0, f1, q);
                p = q;
                q = next;
            }
            return q;
        }
    }

    public static (long X, long Y) Place(Graph g, ReadOnlySpan<Anchor> anchors, int id)
    {
        var n = Isqrt(g.Lights);
        var cap = g.Deg.Length;
        Span<int> want = stackalloc int[anchors.Length + 1];
        for (var i = 0; i < anchors.Length; i++) want[i] = anchors[i].Id;
        want[anchors.Length] = id;
        foreach (var w in want)
            if (w >= cap || g.Deg[w] == 0) throw new InvalidDataException("unknown light");
        var rowOf = new short[cap];
        var colOf = new short[cap];
        rowOf.AsSpan().Fill(-1);
        Span<ushort> prev = stackalloc ushort[n];
        Span<ushort> cur = stackalloc ushort[n];
        fixed (ushort* adj = g.Adj, deg = g.Deg)
        {
            cur[0] = (ushort)FindCorner(g);
            if (n > 1)
            {
                cur[1] = adj[4 * cur[0]];
                for (var c = 2; c < n; c++)
                {
                    int x = cur[c - 1];
                    var next = None;
                    for (var k = 0; k < 4; k++)
                    {
                        var w = adj[4 * x + k];
                        if (w != None && w != cur[c - 2] && deg[w] < 4) next = w;
                    }
                    cur[c] = next;
                }
            }
            for (var c = 0; c < n; c++) { rowOf[cur[c]] = 0; colOf[cur[c]] = (short)c; }
            for (var r = 1; r < n; r++)
            {
                var all = true;
                foreach (var w in want) all &= rowOf[w] >= 0;
                if (all) break;
                var t = prev; prev = cur; cur = t;  // cur now holds row r-2
                for (var c = 0; c < n; c++)
                {
                    int u = prev[c];
                    uint left = c > 0 ? prev[c - 1] : None, right = c + 1 < n ? prev[c + 1] : None;
                    uint up = r > 1 ? cur[c] : None;
                    uint down = None;
                    for (var k = 0; k < 4; k++)
                    {
                        uint w = adj[4 * u + k];
                        if (w != None && w != left && w != right && w != up) down = w;
                    }
                    cur[c] = (ushort)down;
                }
                for (var c = 0; c < n; c++) { rowOf[cur[c]] = (short)r; colOf[cur[c]] = (short)c; }
            }
        }
        var o = anchors[0];
        for (var s = 0; s < 8; s++)
        {
            bool swap = (s & 4) != 0;
            long sx = (s & 2) != 0 ? -1 : 1, sy = (s & 1) != 0 ? -1 : 1;
            (long, long) Offset(int light)
            {
                long dr = rowOf[light] - rowOf[o.Id], dc = colOf[light] - colOf[o.Id];
                return swap ? (sx * dc, sy * dr) : (sx * dr, sy * dc);
            }
            var u1 = Offset(anchors[1].Id);
            long dx = anchors[1].X - o.X, dy = anchors[1].Y - o.Y;
            var spacing = u1.Item1 != 0 ? dx / u1.Item1 : u1.Item2 != 0 ? dy / u1.Item2 : 0;
            if (spacing <= 0) continue;
            var fits = true;
            foreach (var a in anchors)
            {
                var q = Offset(a.Id);
                fits &= o.X + spacing * q.Item1 == a.X && o.Y + spacing * q.Item2 == a.Y;
            }
            if (!fits) continue;
            var tt = Offset(id);
            return (o.X + spacing * tt.Item1, o.Y + spacing * tt.Item2);
        }
        throw new InvalidDataException("no orientation matches the anchors");
    }

    public static string Part2(Graph g)
    {
        var (x, y) = Place(g, Anchors, Target);
        return string.Create(null, stackalloc char[48], $"{x},{y}");
    }
}
