using System.Numerics;
using System.Runtime.CompilerServices;
using System.Runtime.Intrinsics;
using System.Runtime.Intrinsics.X86;

namespace AoC2026.Day09;

/// <summary>
/// Grid with a one-tile obstruction border, flat row-major (stride = width + 2). <see cref="Code"/>: 0x80 for '#'
/// and the border, 0 for '.', otherwise the port mask (bit 0 N, 1 E, 2 S, 3 W).
/// </summary>
public sealed class Board(int height, int width, byte[] code)
{
    public int Height { get; } = height;
    public int Width { get; } = width;
    public int Stride { get; } = width + 2;
    public byte[] Code { get; } = code;
}

/// <summary>
/// Day 9 (optimized set), the C++ design ported: one byte per tile (connected sides in bits 0-3, blocked sides in
/// bits 4-7), the degree rule as a 256-entry table applied in synchronous sweeps (64 tiles per AVX-512 VBMI
/// permute), and for part 2 the path-end rule, which lets the propagation decide the whole loop; a backtracking search
/// with an undo trail remains as the fallback.
/// </summary>
public static unsafe class Solution
{
    private const byte Obst = 0x80, Damaged = 0x00;
    private const ushort Contra = 0x8000;
    private const int MaxSweeps = 48;

    private static readonly byte[] CodeOf = BuildCode();
    private static readonly long[] Cost = BuildCost();
    private static readonly ushort[] Act = BuildAct();
    private static readonly byte[] Act8 = Act.Select(a => (a & Contra) != 0 ? (byte)0 : (byte)a).ToArray();
    private static readonly byte[] Bad = Act.Select(a => (a & Contra) != 0 ? (byte)1 : (byte)0).ToArray();
    private static readonly byte[] Mirror = BuildMirror(); // [a * 4 + d]
    // Cost of a tile state if all four sides are decided, else 0 (obstructions 0xFF cost 0).
    private static readonly byte[] DecidedCost =
        Enumerable.Range(0, 256).Select(v => ((v | (v >> 4)) & 15) == 15 ? (byte)Cost![v & 15] : (byte)0).ToArray();

    private static byte[] BuildCode()
    {
        var t = new byte[256];
        t['#'] = Obst;
        t['|'] = 0b0101; t['-'] = 0b1010; t['F'] = 0b0110; t['7'] = 0b1100; t['L'] = 0b0011; t['J'] = 0b1001;
        return t;
    }

    private static long[] BuildCost()
    {
        var c = new long[16];
        c[0b0101] = 2; c[0b1010] = 3; c[0b0110] = 5; c[0b1100] = 7; c[0b0011] = 11; c[0b1001] = 13;
        return c;
    }

    private static ushort[] BuildAct()
    {
        var a = new ushort[256];
        for (var s = 0; s < 256; s++)
        {
            int y = s & 15, m = s >> 4, f = 15 & ~(y | m);
            int py = BitOperations.PopCount((uint)y), pf = BitOperations.PopCount((uint)f);
            a[s] = s == 0xFF ? (ushort)0
                : (y & m) != 0 || py > 2 || py + pf < 2 ? Contra
                : py == 2 && f != 0 ? (ushort)(f << 4)
                : py + pf == 2 && f != 0 ? (ushort)f
                : (ushort)0;
        }
        return a;
    }

    private static byte[] BuildMirror()
    {
        var t = new byte[256 * 4];
        for (var a = 0; a < 256; a++)
            for (var d = 0; d < 4; d++)
            {
                var o = d ^ 2;
                t[a * 4 + d] = (byte)((((a >> d) & 1) != 0 ? 1 << o : 0) | (((a >> (d + 4)) & 1) != 0 ? 16 << o : 0));
            }
        return t;
    }

    public static Board Parse(ReadOnlySpan<byte> data)
    {
        var len = data.Length;
        var w = data.IndexOf((byte)'\n');
        if (w < 0) w = len;
        var grid = w > 0 && (len % (w + 1) == 0 || len % (w + 1) == w) && !data.Contains((byte)'\r');
        var h = grid ? (len + 1) / (w + 1) : 0;
        for (var r = 0; grid && r + 1 < h; r++) grid = data[r * (w + 1) + w] == '\n';
        if (!grid)
        {
            // General path: trimmed non-empty lines, short lines padded with obstructions.
            var rows = new List<byte[]>();
            foreach (var range in data.Split((byte)'\n'))
            {
                var line = data[range].Trim(" \r"u8);
                if (!line.IsEmpty) rows.Add(line.ToArray());
            }
            var width = rows.Count == 0 ? 0 : rows.Max(r => r.Length);
            var code = new byte[(width + 2) * (rows.Count + 2)];
            Array.Fill(code, Obst);
            for (var r = 0; r < rows.Count; r++)
                for (var c = 0; c < rows[r].Length; c++)
                    code[(r + 1) * (width + 2) + c + 1] = CodeOf[rows[r][c]];
            return new Board(rows.Count, width, code);
        }
        var stride = w + 2;
        var cells = new byte[stride * (h + 2)];
        Array.Fill(cells, Obst);
        fixed (byte* pdata = data, pcells = cells, table = CodeOf)
        {
            for (var r = 0; r < h; r++)
            {
                var src = pdata + r * (w + 1);
                var dst = pcells + (r + 1) * stride + 1;
                for (var c = 0; c < w; c++) dst[c] = table[src[c]];
            }
        }
        return new Board(h, w, cells);
    }

    [MethodImpl(MethodImplOptions.AggressiveInlining)]
    private static byte Facing(byte q, int back, byte yes, byte no)
    {
        var piece = (byte)(q - 1) < 15 ? (((q >> back) & 1) != 0 ? yes : no) : (byte)0;
        return (byte)((q == Obst ? no : 0) | piece);
    }

    /// <summary>Initial side masks from the given pieces, obstructions and given neighbours; obstructions get 0xFF.
    /// Branch-free: 64 tiles per step with AVX-512 compares and selects (the grid is random, so branches on the tile
    /// kind would mispredict constantly).</summary>
    private static void InitialState(Board b, byte* st)
    {
        int s = b.Stride, n = b.Code.Length;
        fixed (byte* c = b.Code)
        {
            for (var i = 0; i < s; i++) { st[i] = 0xFF; st[n - 1 - i] = 0xFF; }
            var i0 = s;
            if (Avx512BW.IsSupported)
            {
                var obst = Vector512.Create(Obst);
                var one = Vector512.Create((byte)1);
                var fifteen = Vector512.Create((byte)15);
                var all = Vector512.Create((byte)0xFF);
                for (; i0 + 64 <= n - s; i0 += 64)
                {
                    var nb = Facing(Vector512.Load(c + i0 - s), 4, 0x01, 0x10, obst, one, fifteen)
                             | Facing(Vector512.Load(c + i0 + 1), 8, 0x02, 0x20, obst, one, fifteen)
                             | Facing(Vector512.Load(c + i0 + s), 1, 0x04, 0x40, obst, one, fifteen)
                             | Facing(Vector512.Load(c + i0 - 1), 2, 0x08, 0x80, obst, one, fifteen);
                    var k = Vector512.Load(c + i0);
                    var own = Vector512.ConditionalSelect(Vector512.Equals(k, obst), all,
                        k | Vector512.ShiftLeft(~k & fifteen, 4));
                    Vector512.ConditionalSelect(Vector512.Equals(k, Vector512<byte>.Zero), nb, own).Store(st + i0);
                }
            }
            for (var i = i0; i < n - s; i++)
            {
                var k = c[i];
                var nb = (byte)(Facing(c[i - s], 2, 0x01, 0x10) | Facing(c[i + 1], 3, 0x02, 0x20) |
                                Facing(c[i + s], 0, 0x04, 0x40) | Facing(c[i - 1], 1, 0x08, 0x80));
                var own = k == Obst ? (byte)0xFF : (byte)(k | ((~k & 15) << 4));
                st[i] = k == Damaged ? nb : own;
            }
        }
    }

    [MethodImpl(MethodImplOptions.AggressiveInlining)]
    private static Vector512<byte> Facing(Vector512<byte> q, byte backBit, byte yes, byte no,
        Vector512<byte> obst, Vector512<byte> one, Vector512<byte> fifteen)
    {
        var isPiece = Vector512.LessThan(q - one, fifteen);
        var points = ~Vector512.Equals(q & Vector512.Create(backBit), Vector512<byte>.Zero);
        var piece = isPiece & Vector512.ConditionalSelect(points, Vector512.Create(yes), Vector512.Create(no));
        return (Vector512.Equals(q, obst) & Vector512.Create(no)) | piece;
    }

    /// <summary>dst[k] = table[src[k]] (dst may be null); returns the OR of all looked-up bytes. AVX-512 VBMI: two
    /// 128-byte permutes (vpermi2b) per 64 bytes, selected by the index's top bit.</summary>
    private static byte LookupOr(byte[] table, byte* src, byte* dst, int count)
    {
        var k = 0;
        byte acc = 0;
        fixed (byte* t = table)
        {
            if (Avx512Vbmi.IsSupported)
            {
                var t0 = Vector512.Load(t); var t1 = Vector512.Load(t + 64);
                var t2 = Vector512.Load(t + 128); var t3 = Vector512.Load(t + 192);
                var any = Vector512<byte>.Zero;
                for (; k + 64 <= count; k += 64)
                {
                    var v = Vector512.Load(src + k);
                    var lo = Avx512Vbmi.PermuteVar64x8x2(t0, v, t1);
                    var hi = Avx512Vbmi.PermuteVar64x8x2(t2, v, t3);
                    var top = Vector512.ShiftRightArithmetic(v.AsSByte(), 7).AsByte();
                    var a = Vector512.ConditionalSelect(top, hi, lo);
                    if (dst != null) a.Store(dst + k);
                    any |= a;
                }
                if (any != Vector512<byte>.Zero) acc = 1;
            }
            for (; k < count; k++)
            {
                var a = t[src[k]];
                if (dst != null) dst[k] = a;
                acc |= a;
            }
        }
        return acc;
    }

    /// <summary>Local rules until nothing changes: synchronous sweeps, then a work-list after MaxSweeps sweeps.</summary>
    private static void LocalFixpoint(Board b, byte* st, byte* act, int* stack, byte* queued)
    {
        int s = b.Stride, n = b.Code.Length;
        for (var sweep = 0; sweep < MaxSweeps; sweep++)
        {
            if (LookupOr(Act8, st + s, act + s, n - 2 * s) == 0) return;
            var i = s;
            if (Avx512BW.IsSupported) // (Vector512.IsHardwareAccelerated is false on this Xeon by default)
            {
                var m22 = Vector512.Create((byte)0x22); var m88 = Vector512.Create((byte)0x88);
                var m44 = Vector512.Create((byte)0x44); var m11 = Vector512.Create((byte)0x11);
                for (; i + 64 <= n - s; i += 64)
                {
                    var v = Vector512.Load(act + i)
                            | Vector512.ShiftLeft(Vector512.Load(act + i - 1) & m22, 2)
                            | Vector512.ShiftRightLogical(Vector512.Load(act + i + 1) & m88, 2)
                            | Vector512.ShiftRightLogical(Vector512.Load(act + i - s) & m44, 2)
                            | Vector512.ShiftLeft(Vector512.Load(act + i + s) & m11, 2);
                    (Vector512.Load(st + i) | v).Store(st + i);
                }
            }
            for (; i < n - s; i++)
                st[i] |= (byte)(act[i] | ((act[i - 1] & 0x22) << 2) | ((act[i + 1] & 0x88) >> 2) |
                                ((act[i - s] & 0x44) >> 2) | ((act[i + s] & 0x11) << 2));
        }
        Span<int> off = [-s, 1, s, -1];
        var topIdx = 0;
        for (var i = s; i < n - s; i++)
        {
            var c = Act8[st[i]] != 0 ? 1 : 0;
            stack[topIdx] = i;
            topIdx += c;
            queued[i] = (byte)c;
        }
        while (topIdx > 0)
        {
            var i = stack[--topIdx];
            queued[i] = 0;
            var a = Act8[st[i]];
            st[i] |= a;
            for (var d = 0; d < 4; d++)
            {
                var j = i + off[d];
                st[j] |= Mirror[a * 4 + d];
                var c = Act8[st[j]] != 0 && queued[j] == 0 && a != 0 ? 1 : 0;
                stack[topIdx] = j;
                topIdx += c;
                queued[j] |= (byte)c;
            }
        }
    }

    /// <summary>Σ cost × (1 + row + 1000 × column) over decided tiles; per row (1 + row) Σ cost + 1000 Σ cost × column.</summary>
    private static long BoardCost(Board b, byte* st)
    {
        long total = 0;
        fixed (byte* cost = DecidedCost)
        {
            for (var r = 0; r < b.Height; r++)
            {
                var row = st + (r + 1) * b.Stride + 1;
                int s1 = 0, s2 = 0;
                for (var c = 0; c < b.Width; c++)
                {
                    int v = cost[row[c]];
                    s1 += v;
                    s2 += v * c;
                }
                total += (1 + r) * (long)s1 + 1000L * s2;
            }
        }
        return total;
    }

    public static long Part1(Board b)
    {
        var n = b.Code.Length;
        var st = GC.AllocateUninitializedArray<byte>(n);
        var act = new byte[n];
        var stack = GC.AllocateUninitializedArray<int>(n + 4);
        var queued = new byte[n];
        fixed (byte* pst = st, pact = act, pq = queued)
        fixed (int* pstack = stack)
        {
            InitialState(b, pst);
            LocalFixpoint(b, pst, pact, pstack, pq);
            return BoardCost(b, pst);
        }
    }

    public static long Part2(Board b) => new Loop(b).Solve();

    /// <summary>Part 2: local rules + path-end rule; depth-first search with an undo trail for whatever is left.</summary>
    private sealed class Loop
    {
        private readonly Board b;
        private readonly int s, n;
        private readonly int[] off;
        private readonly byte[] st;
        private readonly int[] end, len, stack;
        private readonly byte[] queued;
        private int top, tiles;
        private bool record;
        private readonly List<(int Idx, int Old)> trail = [];
        private long answer;

        public Loop(Board board)
        {
            b = board;
            s = b.Stride;
            n = b.Code.Length;
            off = [-s, 1, s, -1];
            st = GC.AllocateUninitializedArray<byte>(n);
            end = GC.AllocateUninitializedArray<int>(n);
            len = GC.AllocateUninitializedArray<int>(n);
            stack = GC.AllocateUninitializedArray<int>(n + 4);
            queued = new byte[n];
        }

        public long Solve()
        {
            fixed (byte* pst = st, pq = queued)
            fixed (int* pstack = stack)
            {
                InitialState(b, pst);
                var act = new byte[n];
                fixed (byte* pact = act) LocalFixpoint(b, pst, pact, pstack, pq);
                if (LookupOr(Bad, pst, null, n) != 0) return 0; // contradiction: not a valid board
                // Tile counts and the path ends (tiles with exactly one connection), 64 tiles per step.
                var connected = 0;
                var ends = new List<int>(n / 8);
                var i0 = 0;
                if (Avx512BW.IsSupported)
                {
                    var all = Vector512.Create((byte)0xFF);
                    var low = Vector512.Create((byte)15);
                    for (; i0 + 64 <= n; i0 += 64)
                    {
                        var v = Vector512.Load(pst + i0);
                        var isTile = ~Vector512.Equals(v, all);
                        var y = v & low;
                        var hasOne = isTile & ~Vector512.Equals(y, Vector512<byte>.Zero);
                        var single = hasOne & Vector512.Equals(y & (y - Vector512.Create((byte)1)), Vector512<byte>.Zero);
                        tiles += BitOperations.PopCount(isTile.ExtractMostSignificantBits());
                        connected += BitOperations.PopCount(hasOne.ExtractMostSignificantBits());
                        for (var m = single.ExtractMostSignificantBits(); m != 0; m &= m - 1)
                            ends.Add(i0 + BitOperations.TrailingZeroCount(m));
                    }
                }
                for (var i = i0; i < n; i++)
                {
                    if (st[i] == 0xFF) continue;
                    tiles++;
                    var y = st[i] & 15;
                    if (y != 0) connected++;
                    if (BitOperations.PopCount((uint)y) == 1) ends.Add(i);
                }
                WalkPaths(pst, ends);
                var covered = 0;
                foreach (var e in ends) covered += end[e] > e ? len[e] : 0;
                if (covered != connected) return ClosedLoop(connected);
                // Path-end rule for the paths found: two ends of one path that are neighbours must not be connected.
                foreach (var i in ends)
                {
                    var f = end[i];
                    if (f <= i || len[i] >= tiles) continue;
                    var d = f - i == 1 ? 1 : f - i == s ? 2 : -1;
                    if (d >= 0 && ((st[i] | (st[i] >> 4)) & (1 << d)) == 0 && !SetSide(i, d, false)) return 0;
                }
                if (!Propagate()) return 0;
                record = true;
                return Search(s) ? answer : 0;
            }
        }

        /// <summary>Walks every path end to end with eight walkers side by side (one hop is a dependency chain); a
        /// walker at its far end stores partner end and length at both ends and takes the next unvisited end.</summary>
        private void WalkPaths(byte* pst, List<int> ends)
        {
            const int W = 8;
            var done = new bool[n];
            Span<int> off5 = [off[0], off[1], off[2], off[3], 0];
            Span<int> wStart = stackalloc int[W], wCur = stackalloc int[W], wIn = stackalloc int[W], wLen = stackalloc int[W];
            int k = 0, active = 0;
            for (var w = 0; w < W; w++) active += Start(w, wStart, wCur, wIn, wLen) ? 1 : 0;
            while (active > 0)
            {
                for (var w = 0; w < W; w++)
                {
                    var rest = (uint)(pst[wCur[w]] & 15) & ~(uint)wIn[w];
                    if (rest != 0)
                    {
                        wCur[w] += off5[BitOperations.TrailingZeroCount(rest)];
                        wIn[w] = (int)(((rest << 2) | (rest >> 2)) & 15);
                        wLen[w]++;
                    }
                    else if (wIn[w] != 15)
                    {
                        int a = wStart[w], c = wCur[w];
                        done[c] = true;
                        end[a] = c; end[c] = a;
                        len[a] = wLen[w]; len[c] = wLen[w];
                        if (!Start(w, wStart, wCur, wIn, wLen)) active--;
                    }
                }
            }

            bool Start(int w, Span<int> ws, Span<int> wc, Span<int> wi, Span<int> wl)
            {
                while (k < ends.Count && done[ends[k]]) k++;
                if (k == ends.Count) { ws[w] = wc[w] = 0; wi[w] = 15; wl[w] = 0; return false; } // parked
                var e = ends[k++];
                var d0 = BitOperations.TrailingZeroCount((uint)(st[e] & 15));
                done[e] = true;
                ws[w] = e; wc[w] = e + off[d0]; wi[w] = 1 << (d0 ^ 2); wl[w] = 2;
                return true;
            }
        }

        private long ClosedLoop(int connected)
        {
            if (connected != tiles) return 0;
            for (var i = 0; i < n; i++)
                if (st[i] != 0xFF && BitOperations.PopCount((uint)(st[i] & 15)) != 2) return 0;
            var start = Array.FindIndex(st, v => v != 0xFF);
            int cur = start, came = 0, count = 0;
            do
            {
                var d = BitOperations.TrailingZeroCount((uint)(st[cur] & 15) & ~(uint)came);
                cur += off[d];
                came = 1 << (d ^ 2);
                count++;
            } while (cur != start);
            if (count != tiles) return 0;
            fixed (byte* pst = st) return BoardCost(b, pst);
        }

        private void SetSt(int i, int v) { if (record) trail.Add((i, st[i])); st[i] = (byte)v; }
        private void SetEnd(int i, int v) { if (record) trail.Add((n + i, end[i])); end[i] = v; }
        private void SetLen(int i, int v) { if (record) trail.Add((2 * n + i, len[i])); len[i] = v; }

        private void Push(int i)
        {
            if (queued[i] == 0 && Act[st[i]] != 0) { queued[i] = 1; stack[top++] = i; }
        }

        private void ClearStack()
        {
            while (top > 0) queued[stack[--top]] = 0;
        }

        /// <summary>Path bookkeeping for a new connection a-b; a tile with one connection now was a path of its own.</summary>
        private bool Join(int a, int c)
        {
            var soloA = BitOperations.PopCount((uint)(st[a] & 15)) == 1;
            var soloC = BitOperations.PopCount((uint)(st[c] & 15)) == 1;
            int ea = soloA ? a : end[a], ec = soloC ? c : end[c];
            if (ea == c) return len[a] == tiles; // closes a loop: only the loop through every tile
            var l = (soloA ? 1 : len[a]) + (soloC ? 1 : len[c]);
            SetEnd(ea, ec); SetEnd(ec, ea); SetLen(ea, l); SetLen(ec, l);
            if (l < tiles)
            {
                var diff = ec - ea;
                var d = diff == 1 ? 1 : diff == -1 ? 3 : diff == s ? 2 : diff == -s ? 0 : -1;
                if (d >= 0 && ((st[ea] | (st[ea] >> 4)) & (1 << d)) == 0) return SetSide(ea, d, false);
            }
            return true;
        }

        private bool SetSide(int i, int d, bool connect)
        {
            int j = i + off[d], o = d ^ 2;
            int vi = st[i], vj = st[j];
            if (connect)
            {
                if ((vi & (16 << d)) != 0 || (vj & (16 << o)) != 0 ||
                    BitOperations.PopCount((uint)(vi & 15)) >= 2 || BitOperations.PopCount((uint)(vj & 15)) >= 2)
                    return false;
                SetSt(i, vi | (1 << d)); SetSt(j, vj | (1 << o));
                Push(i); Push(j);
                return Join(i, j);
            }
            if ((vi & (1 << d)) != 0 || (vj & (1 << o)) != 0) return false;
            SetSt(i, vi | (16 << d)); SetSt(j, vj | (16 << o));
            Push(i); Push(j);
            return true;
        }

        private bool Propagate()
        {
            while (top > 0)
            {
                var i = stack[--top];
                queued[i] = 0;
                var a = Act[st[i]];
                if (a == 0) continue;
                if ((a & Contra) != 0) { ClearStack(); return false; }
                for (var bits = (uint)(a | (a >> 4)) & 15; bits != 0; bits &= bits - 1)
                {
                    var d = BitOperations.TrailingZeroCount(bits);
                    if (((st[i] | (st[i] >> 4)) & (1 << d)) != 0) continue; // decided meanwhile (by a join)
                    if (!SetSide(i, d, ((a >> d) & 1) != 0)) { ClearStack(); return false; }
                }
            }
            return true;
        }

        private void Undo(int mark)
        {
            for (var k = trail.Count - 1; k >= mark; k--)
            {
                var (idx, old) = trail[k];
                if (idx < n) st[idx] = (byte)old;
                else if (idx < 2 * n) end[idx - n] = old;
                else len[idx - 2 * n] = old;
            }
            trail.RemoveRange(mark, trail.Count - mark);
        }

        /// <summary>Depth-first search over the sides left unknown (east / south, row-major from `from`).</summary>
        private bool Search(int from)
        {
            var i = from;
            while (i < n - s && (~(st[i] | (st[i] >> 4)) & 6) == 0) i++;
            if (i == n - s)
            {
                fixed (byte* pst = st) answer = BoardCost(b, pst);
                return true;
            }
            var d = (~(st[i] | (st[i] >> 4)) & 2) != 0 ? 1 : 2;
            var mark = trail.Count;
            foreach (var connect in (ReadOnlySpan<bool>)[true, false])
            {
                if (SetSide(i, d, connect) && Propagate() && Search(i)) return true;
                ClearStack();
                Undo(mark);
            }
            return false;
        }
    }
}
