using System.Numerics;
using System.Runtime.CompilerServices;

namespace AoC2026.Day07;

public enum Kind : byte { At, Offset, Between }

/// <summary>Rules in flat arrays; names are dense ids found through an open-addressing table of 64-bit keys.</summary>
public sealed class Manual
{
    public ulong[] Keys = new ulong[2048];
    public int[] Slots = new int[2048];
    public int Names;
    public int Count;
    public Kind[] Kind = [];
    public int[] Target = [], A = [], B = [], X = [], Y = [];

    public int Find(string name)
    {
        var key = Solution.KeyOf(name);
        var shift = 64 - BitOperations.TrailingZeroCount(Keys.Length);
        var h = (int)((key * Solution.Golden) >> shift);
        while (Keys[h] != 0)
        {
            if (Keys[h] == key) return Slots[h];
            h = (h + 1) & (Keys.Length - 1);
        }
        return -1;
    }
}

/// <summary>
/// Day 7 (optimized set), same design as the C++ variant: SWAR names (a name of up to 8 letters is its own 64-bit
/// key) and numbers; part 1 = forward worklist with a CSR waiting list; part 2 = weighted union-find with
/// potentials for "at"/offset rules, one equation per "between" rule over component values, sparse elimination
/// with Markowitz pivoting (bucket queue) and fraction-free updates modulo 2^61-1; X's variable is never a pivot,
/// so X is determined iff a row {X: c} remains.
/// </summary>
public static unsafe class Solution
{
    public const ulong Golden = 0x9E3779B97F4A7C15UL;
    private const ulong P = (1UL << 61) - 1;

    private static ulong Pack(ReadOnlySpan<byte> s)
    {
        ulong k = 0;
        foreach (var c in s) k = k * 27 + (ulong)(c - 'A' + 1);
        return k;
    }

    public static ulong KeyOf(string name)
    {
        if (name.Length <= 8)
        {
            ulong k = 0;
            for (var i = 0; i < name.Length; i++) k |= (ulong)name[i] << (8 * i);
            return k;
        }
        return Pack(System.Text.Encoding.ASCII.GetBytes(name)) | 1UL << 63;
    }

    private static int Id(Manual m, ulong key, ref int shift)
    {
        var mask = m.Keys.Length - 1;
        var h = (int)((key * Golden) >> shift);
        while (true)
        {
            var k = m.Keys[h];
            if (k == key) return m.Slots[h];
            if (k == 0) break;
            h = (h + 1) & mask;
        }
        m.Keys[h] = key;
        m.Slots[h] = m.Names;
        if (++m.Names * 2 > m.Keys.Length)
        {
            var oldK = m.Keys;
            var oldS = m.Slots;
            m.Keys = new ulong[oldK.Length * 2];
            m.Slots = new int[oldK.Length * 2];
            shift--;
            mask = m.Keys.Length - 1;
            for (var i = 0; i < oldK.Length; i++)
                if (oldK[i] != 0)
                {
                    var hh = (int)((oldK[i] * Golden) >> shift);
                    while (m.Keys[hh] != 0) hh = (hh + 1) & mask;
                    m.Keys[hh] = oldK[i];
                    m.Slots[hh] = oldS[i];
                }
        }
        return m.Names - 1;
    }

    [MethodImpl(MethodImplOptions.NoInlining)]
    private static void Bad(string what) => throw new InvalidDataException(what);

    private static int Name(byte* b, ref int p, Manual m, ref int shift)
    {
        var w = Unsafe.ReadUnaligned<ulong>(b + p);
        var x = w - 0x4141414141414141UL;
        var mm = (x | (x + 0x6666666666666666UL)) & 0x8080808080808080UL;
        var len = mm != 0 ? BitOperations.TrailingZeroCount(mm) >> 3 : 8;
        if (len == 0) Bad("bad name");
        if (len < 8 || (uint)(b[p + 8] - 'A') >= 26)
        {
            p += len;
            return Id(m, w & (~0UL >> (64 - 8 * len)), ref shift);
        }
        var s = p;
        while ((uint)(b[p] - 'A') < 26) p++;
        if (p - s > 13) Bad("name too long");
        return Id(m, Pack(new ReadOnlySpan<byte>(b + s, p - s)) | 1UL << 63, ref shift);
    }
    private static int Integer(byte* b, ref int p)
    {
        var neg = b[p] == '-';
        if (b[p] == '-' || b[p] == '+') p++;
        var x = Unsafe.ReadUnaligned<ulong>(b + p) - 0x3030303030303030UL;
        var bad = (x | (x + 0x7676767676767676UL)) & 0x8080808080808080UL;
        var len = BitOperations.TrailingZeroCount(bad) >> 3;
        if (len == 0 || len > 7) Bad("bad number");
        x <<= 64 - 8 * len;
        x = x * 10 + (x >> 8);
        x = ((x & 0x00FF00FF00FF00FFUL) * (1 + (100UL << 16))) >> 16;
        x = ((x & 0x0000FFFF0000FFFFUL) * (1 + (10000UL << 32))) >> 32;
        p += len;
        return neg ? -(int)x : (int)x;
    }
    [MethodImpl(MethodImplOptions.AggressiveInlining)]
    private static void Expect(byte* b, ref int p, ReadOnlySpan<byte> lit)
    {
        if (!new ReadOnlySpan<byte>(b + p, lit.Length).SequenceEqual(lit)) Bad("syntax");
        p += lit.Length;
    }

    public static Manual Parse(ReadOnlySpan<byte> text)
    {
        var lines = text.Count((byte)'\n') + 1;
        var m = new Manual
        {
            Kind = new Kind[lines], Target = new int[lines], A = new int[lines], B = new int[lines],
            X = new int[lines], Y = new int[lines],
        };
        var shift = 64 - 11;
        var buf = GC.AllocateUninitializedArray<byte>(text.Length + 16);
        text.CopyTo(buf);
        buf.AsSpan(text.Length).Fill((byte)'\n');
        var end = text.Length;
        var r = 0;
        fixed (byte* b = buf)
        {
            var p = 0;
            while (p < end)
            {
                var c = b[p];
                if (c == '\n' || c == '\r' || c == ' ') { p++; continue; }
                m.Target[r] = Name(b, ref p, m, ref shift);
                Expect(b, ref p, " is "u8);
                if (b[p] == 'b')
                {
                    Expect(b, ref p, "between "u8);
                    m.A[r] = Name(b, ref p, m, ref shift);
                    Expect(b, ref p, " and "u8);
                    m.B[r] = Name(b, ref p, m, ref shift);
                    m.Kind[r] = Kind.Between;
                }
                else if (b[p] == 'a')
                {
                    Expect(b, ref p, "at "u8);
                    m.X[r] = Integer(b, ref p);
                    Expect(b, ref p, ","u8);
                    m.Y[r] = Integer(b, ref p);
                    m.Kind[r] = Kind.At; m.A[r] = -1; m.B[r] = -1;
                }
                else
                {
                    m.X[r] = Integer(b, ref p);
                    Expect(b, ref p, ","u8);
                    m.Y[r] = Integer(b, ref p);
                    Expect(b, ref p, " from "u8);
                    m.A[r] = Name(b, ref p, m, ref shift);
                    m.Kind[r] = Kind.Offset; m.B[r] = -1;
                }
                r++;
            }
        }
        m.Count = r;
        return m;
    }

    public static (long X, long Y)?[] Resolve(Manual m)
    {
        var n = m.Names;
        var rules = m.Count;
        var start = new int[n + 2];
        var pending = new int[rules];
        var queue = new int[rules];
        int qn = 0;
        for (var r = 0; r < rules; r++)
        {
            var c = 0;
            if (m.Kind[r] == Kind.Offset) { start[m.A[r] + 2]++; c = 1; }
            else if (m.Kind[r] == Kind.Between)
            {
                start[m.A[r] + 2]++; c = 1;
                if (m.B[r] != m.A[r]) { start[m.B[r] + 2]++; c = 2; }
            }
            pending[r] = c;
            if (c == 0) queue[qn++] = r;
        }
        for (var v = 0; v < n; v++) start[v + 2] += start[v + 1];
        var waiting = new int[start[n + 1]];
        for (var r = 0; r < rules; r++)
        {
            if (m.Kind[r] == Kind.At) continue;
            waiting[start[m.A[r] + 1]++] = r;
            if (m.Kind[r] == Kind.Between && m.B[r] != m.A[r]) waiting[start[m.B[r] + 1]++] = r;
        }
        var known = new bool[n];
        var xs = new long[n];
        var ys = new long[n];
        for (var qi = 0; qi < qn; qi++)
        {
            var r = queue[qi];
            var t = m.Target[r];
            if (known[t]) continue;
            switch (m.Kind[r])
            {
                case Kind.At: xs[t] = m.X[r]; ys[t] = m.Y[r]; break;
                case Kind.Offset: xs[t] = xs[m.A[r]] + m.X[r]; ys[t] = ys[m.A[r]] + m.Y[r]; break;
                default: xs[t] = (xs[m.A[r]] + xs[m.B[r]]) / 2; ys[t] = (ys[m.A[r]] + ys[m.B[r]]) / 2; break;
            }
            known[t] = true;
            for (var i = start[t]; i < start[t + 1]; i++)
                if (--pending[waiting[i]] == 0) queue[qn++] = waiting[i];
        }
        var pos = new (long, long)?[n];
        for (var v = 0; v < n; v++) if (known[v]) pos[v] = (xs[v], ys[v]);
        return pos;
    }

    public static string Part1(Manual m)
    {
        var id = m.Find("SHOVEL");
        if (id < 0) Bad("no SHOVEL");
        var p = Resolve(m)[id] ?? throw new InvalidDataException("SHOVEL cannot be placed");
        return $"{p.Item1},{p.Item2}";
    }

    [MethodImpl(MethodImplOptions.AggressiveInlining)]
    private static ulong MulMod(ulong a, ulong b)
    {
        var hi = Math.BigMul(a, b, out var lo);
        var r = (lo & P) + ((lo >> 61) | (hi << 3));
        return r >= P ? r - P : r;
    }

    [MethodImpl(MethodImplOptions.AggressiveInlining)]
    private static ulong SubMod(ulong a, ulong b) => a >= b ? a - b : a + P - b;

    private static ulong Mod(long v)
    {
        var r = v % (long)P;
        return (ulong)(r < 0 ? r + (long)P : r);
    }

    private static ulong PowMod(ulong a, ulong e)
    {
        ulong r = 1;
        for (; e != 0; e >>= 1, a = MulMod(a, a))
            if ((e & 1) != 0) r = MulMod(r, a);
        return r;
    }

    private static long Symmetric(ulong v)
    {
        var s = v > P / 2 ? -(long)(P - v) : (long)v;
        if (Math.Abs(s) > 1L << 52) Bad("position is not an integer");
        return s;
    }

    public static (long X, long Y)? Solve(Manual m, int id)
    {
        var n = m.Names;
        var origin = n;
        var rules = m.Count;
        var parent = new int[n + 1];
        var px = new long[n + 1];
        var py = new long[n + 1];
        for (var v = 0; v <= n; v++) parent[v] = v;
        Span<int> path = stackalloc int[n + 1];
        int Find(int v, Span<int> path)
        {
            var k = 0;
            while (parent[v] != v) { path[k++] = v; v = parent[v]; }
            for (var i = k - 1; i >= 0; i--)
            {
                var u = path[i];
                var pu = parent[u];
                if (pu != v) { px[u] += px[pu]; py[u] += py[pu]; }
                parent[u] = v;
            }
            return v;
        }
        for (var r = 0; r < rules; r++)
        {
            if (m.Kind[r] == Kind.Between) continue;
            int t = m.Target[r], a = m.Kind[r] == Kind.At ? origin : m.A[r];
            int rt = Find(t, path), ra = Find(a, path);
            if (rt == ra) continue;
            parent[rt] = ra;
            px[rt] = px[a] + m.X[r] - px[t];
            py[rt] = py[a] + m.Y[r] - py[t];
        }
        var ro = Find(origin, path);
        long vox = -px[origin], voy = -py[origin];
        var rx = Find(id, path);
        if (rx == ro) return (vox + px[id], voy + py[id]);

        const int Cap = 24;
        var betweens = 0;
        for (var r = 0; r < rules; r++) if (m.Kind[r] == Kind.Between) betweens++;
        var varOf = new int[n + 1];
        Array.Fill(varOf, -1);
        var vars = 0;
        var tv = GC.AllocateUninitializedArray<int>(betweens * Cap);
        var tc = GC.AllocateUninitializedArray<ulong>(betweens * Cap);
        var len = new byte[betweens];
        var rhsX = new ulong[betweens];
        var rhsY = new ulong[betweens];
        var rows = 0;
        Span<int> rv = stackalloc int[3];
        Span<long> cf = stackalloc long[3];
        for (var r = 0; r < rules; r++)
        {
            if (m.Kind[r] != Kind.Between) continue;
            var cnt = 0;
            long bx = 0, by = 0;
            for (var k = 0; k < 3; k++)
            {
                var v = k == 0 ? m.Target[r] : k == 1 ? m.A[r] : m.B[r];
                long coef = k == 0 ? 2 : -1;
                var root = Find(v, path);
                bx -= coef * px[v]; by -= coef * py[v];
                if (root == ro) { bx -= coef * vox; by -= coef * voy; continue; }
                if (varOf[root] < 0) varOf[root] = vars++;
                var var = varOf[root];
                var j = 0;
                while (j < cnt && rv[j] != var) j++;
                if (j == cnt) { rv[cnt] = var; cf[cnt++] = 0; }
                cf[j] += coef;
            }
            var bse = rows * Cap;
            var l = 0;
            for (var j = 0; j < cnt; j++)
                if (cf[j] != 0) { tv[bse + l] = rv[j]; tc[bse + l] = Mod(cf[j]); l++; }
            len[rows] = (byte)l;
            rhsX[rows] = Mod(bx); rhsY[rows] = Mod(by);
            rows++;
        }
        if (varOf[rx] < 0) return null;
        var xv = varOf[rx];

        // occurrence lists: fixed inline capacity per variable with a shared overflow (rare) handled by growing
        var occCap = 8;
        var occ = new int[vars * occCap];
        var occN = new int[vars];
        void OccPush(int var, int row)
        {
            if (occN[var] == occCap)
            {
                var bigger = new int[vars * occCap * 2];
                for (var v = 0; v < vars; v++) Array.Copy(occ, v * occCap, bigger, v * occCap * 2, occN[v]);
                occ = bigger;
                occCap *= 2;
            }
            occ[var * occCap + occN[var]++] = row;
        }
        void OccRemove(int var, int row)
        {
            var bse = var * occCap;
            var cnt = occN[var];
            for (var i = 0; i < cnt; i++)
                if (occ[bse + i] == row) { occ[bse + i] = occ[bse + cnt - 1]; occN[var] = cnt - 1; return; }
        }
        for (var r = 0; r < rows; r++)
            for (var j = 0; j < len[r]; j++) OccPush(tv[r * Cap + j], r);

        var maxCount = rows + 1;
        var head = new int[maxCount + 1];
        Array.Fill(head, -1);
        var next = new int[vars];
        var prev = new int[vars];
        var bucketOf = new int[vars];
        Array.Fill(bucketOf, -1);
        var dead = new bool[vars];
        var minBucket = maxCount;
        void Unlink(int v)
        {
            var bk = bucketOf[v];
            if (bk < 0) return;
            if (prev[v] >= 0) next[prev[v]] = next[v]; else head[bk] = next[v];
            if (next[v] >= 0) prev[next[v]] = prev[v];
            bucketOf[v] = -1;
        }
        void Link(int v)
        {
            var bk = occN[v];
            prev[v] = -1; next[v] = head[bk];
            if (head[bk] >= 0) prev[head[bk]] = v;
            head[bk] = v; bucketOf[v] = bk;
            if (bk < minBucket) minBucket = bk;
        }
        void Touch(int v)
        {
            if (v == xv || dead[v]) return;
            Unlink(v);
            Link(v);
        }
        for (var v = 0; v < vars; v++) if (v != xv) Link(v);
        var list = new int[16];
        while (true)
        {
            while (minBucket <= maxCount && head[minBucket] < 0) minBucket++;
            if (minBucket > maxCount) break;
            var v = head[minBucket];
            Unlink(v);
            dead[v] = true;
            var c = occN[v];
            if (c == 0) continue;
            var ob = v * occCap;
            var r = occ[ob];
            for (var i = 1; i < c; i++) if (len[occ[ob + i]] < len[r]) r = occ[ob + i];
            if (list.Length < c) list = new int[c * 2];
            var mm = 0;
            for (var i = 0; i < c; i++) if (occ[ob + i] != r) list[mm++] = occ[ob + i];
            var rb = r * Cap;
            int lr = len[r];
            ulong a = 0;
            for (var j = 0; j < lr; j++) if (tv[rb + j] == v) a = tc[rb + j];
            for (var oi = 0; oi < mm; oi++)
            {
                var i = list[oi];
                var eb = i * Cap;
                int le = len[i];
                ulong bc = 0;
                for (var j = 0; j < le; j++) if (tv[eb + j] == v) bc = tc[eb + j];
                for (var j = 0; j < le; j++) tc[eb + j] = MulMod(tc[eb + j], a);
                for (var k = 0; k < lr; k++)
                {
                    var var = tv[rb + k];
                    var d = MulMod(bc, tc[rb + k]);
                    var j = 0;
                    while (j < le && tv[eb + j] != var) j++;
                    if (j == le)
                    {
                        if (d != 0)
                        {
                            if (le == Cap) Bad("row too long");
                            tv[eb + le] = var; tc[eb + le] = P - d; le++;
                            OccPush(var, i);
                            Touch(var);
                        }
                    }
                    else if ((tc[eb + j] = SubMod(tc[eb + j], d)) == 0)
                    {
                        le--;
                        tv[eb + j] = tv[eb + le]; tc[eb + j] = tc[eb + le];
                        OccRemove(var, i);
                        Touch(var);
                    }
                }
                len[i] = (byte)le;
                rhsX[i] = SubMod(MulMod(rhsX[i], a), MulMod(bc, rhsX[r]));
                rhsY[i] = SubMod(MulMod(rhsY[i], a), MulMod(bc, rhsY[r]));
            }
            for (var j = 0; j < lr; j++)
            {
                OccRemove(tv[rb + j], r);
                Touch(tv[rb + j]);
            }
            len[r] = 0;
        }
        for (var r = 0; r < rows; r++)
            if (len[r] == 1 && tv[r * Cap] == xv)
            {
                var inv = PowMod(tc[r * Cap], P - 2);
                return (Symmetric(MulMod(rhsX[r], inv)) + px[id], Symmetric(MulMod(rhsY[r], inv)) + py[id]);
            }
        return null;
    }

    public static string Part2(Manual m)
    {
        var id = m.Find("X");
        if (id < 0) Bad("no X");
        var p = Solve(m, id) ?? throw new InvalidDataException("X is not determined");
        return $"{p.Item1},{p.Item2}";
    }
}
