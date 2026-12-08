import random
import unittest

import solution

EXAMPLE = b"""A is at 10606,13707
B is +17,-161 from A
C is -91,+60 from D
E is at 10379,13888
G is +0,-0 from H
SHOVEL is between F and C
F is at 9960,13817
D is between E and B
"""
BACKWARDS = b"M is between P and Q\nP is +2,+0 from Q\nM is at 5,5\nX is -1,+3 from Q\nZ is between X and UNKNOWN\n"


def name(i):
    s = ""
    v = i + 1
    while v > 0:
        s = chr(65 + (v - 1) % 26) + s
        v = (v - 1) // 26
    return s.encode()


class Examples(unittest.TestCase):
    def test_examples(self):
        m = solution.parse(EXAMPLE)
        pos = solution.resolve(m)
        self.assertEqual(pos[b"B"], (10623, 13546))
        self.assertEqual(pos[b"D"], (10501, 13717))
        self.assertNotIn(b"G", pos)
        self.assertEqual(solution.part1(m), "10185,13797")
        for n in (b"A", b"B", b"C", b"D", b"E", b"F", b"G", b"H", b"SHOVEL"):
            self.assertEqual(solution.solve(m, n), pos.get(n), n)
        back = solution.parse(BACKWARDS)
        self.assertNotIn(b"X", solution.resolve(back))
        self.assertEqual(solution.part2(back), "3,8")
        self.assertIsNone(solution.solve(back, b"Z"))

    def test_random_manuals(self):
        rng = random.Random(7)
        for _ in range(300):
            n = 5 + rng.randrange(120)
            pts = [(rng.randrange(2000) * 2, rng.randrange(2000) * 2) for _ in range(n)]
            lines = []
            for _ in range(n + rng.randrange(n)):
                t = rng.randrange(len(pts))
                kind = rng.randrange(10)
                if kind == 0:
                    lines.append(b"%s is at %d,%d" % (name(t), *pts[t]))
                elif kind < 5:
                    a = rng.randrange(len(pts))
                    lines.append(b"%s is %+d,%+d from %s" % (name(t), pts[t][0] - pts[a][0], pts[t][1] - pts[a][1], name(a)))
                else:
                    a, b = rng.randrange(len(pts)), rng.randrange(len(pts))
                    if (pts[a][0] + pts[b][0]) % 2 or (pts[a][1] + pts[b][1]) % 2:
                        continue
                    pts.append(((pts[a][0] + pts[b][0]) // 2, (pts[a][1] + pts[b][1]) // 2))
                    lines.append(b"%s is between %s and %s" % (name(len(pts) - 1), name(a), name(b)))
            m = solution.parse(b"\n".join(lines) + b"\n")
            fwd = solution.resolve(m)
            for i, p in enumerate(pts):
                s = solution.solve(m, name(i))
                if name(i) in fwd:
                    self.assertEqual(fwd[name(i)], p)
                    self.assertIsNotNone(s)
                if s is not None:
                    self.assertEqual(s, p)


if __name__ == "__main__":
    unittest.main()
