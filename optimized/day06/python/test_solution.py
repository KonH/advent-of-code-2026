import random
import unittest

import solution

EXAMPLE = b"7-8\n6-9,8\n1-4,6\n5-7,6,2\n9-2,4\n3-1\n8-3\n"


class Examples(unittest.TestCase):
    def test_examples(self):
        g = solution.parse(EXAMPLE)
        self.assertEqual(g.lights, 9)
        self.assertEqual(solution.part1(g), 6)
        self.assertEqual(solution.place(g, ((1, 11, 20), (2, 10, 22), (3, 12, 20)), 7), (12, 22))
        self.assertEqual(solution.place(g, ((1, 22, 40), (2, 20, 44), (3, 24, 40)), 7), (24, 44))
        self.assertEqual(solution.parse(b"1-2\n2-1\n3-1,4\n4-2\n").lights, 4)

    def test_random_grids(self):
        rng = random.Random(6)
        for _ in range(200):
            n = 3 + 2 * rng.randrange(12)
            ids = rng.sample(range(1, 3001), n * n)
            at = lambda r, c: ids[r * n + c]
            wires = [[] for _ in range(n * n)]

            def wire(i, j):
                if rng.randrange(2):
                    i, j = j, i
                wires[i].append(j)
                if rng.randrange(10) == 0:
                    wires[j].append(i)

            for r in range(n):
                for c in range(n):
                    if c + 1 < n:
                        wire(r * n + c, r * n + c + 1)
                    if r + 1 < n:
                        wire(r * n + c, (r + 1) * n + c)
            order = list(range(n * n))
            rng.shuffle(order)
            text = "".join(f"{ids[i]}-{','.join(str(ids[k]) for k in wires[i])}\n" for i in order if wires[i])
            g = solution.parse(text.encode())
            self.assertEqual(g.lights, n * n)
            self.assertEqual(solution.part1(g), at(n // 2, n // 2))
            sw, sx, sy, sp = rng.randrange(2), rng.choice((1, -1)), rng.choice((1, -1)), 1 + rng.randrange(5)

            def plane(r, c):
                a, b = (c, r) if sw else (r, c)
                return 100 + sp * sx * a, 200 + sp * sy * b

            (r0, c0), (r1, c1), (r2, c2), (rt, ct) = [(rng.randrange(n), rng.randrange(n)) for _ in range(4)]
            if (r0, c0) == (r1, c1) or (r0 - r1) * (c0 - c2) == (r0 - r2) * (c0 - c1):
                continue
            an = tuple((at(r, c), *plane(r, c)) for r, c in ((r0, c0), (r1, c1), (r2, c2)))
            self.assertEqual(solution.place(g, an, at(rt, ct)), plane(rt, ct))


if __name__ == "__main__":
    unittest.main()
