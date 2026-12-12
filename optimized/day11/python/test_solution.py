import random
import unittest

import solution

EXAMPLE = b"""\
acc = acc + 48 if acc < 460
acc = 1538 - acc
acc = 2109 - acc if acc > 1055
acc = acc + 513
acc = acc + -8 if acc > 1554
acc = 3937 - acc
acc = 4773 - acc if acc > 2385
acc = acc + 1 if acc > 2380
acc = 4765 - acc if acc < 2382
acc = acc + -1 if acc < 2384
acc = 4769 - acc if acc < 2385
acc = acc + -359
"""


def intervals_fast(data, target):
    """Final interval lists of the fast path (re-runs it step by step through the generic result check)."""
    program, steps = data
    return solution._generic(program, target)


class Examples(unittest.TestCase):
    def test_statement_snippets(self):
        self.assertEqual(solution.run(solution.parse(b"acc = acc + -3")[0], 11), 8)
        self.assertEqual(solution.run(solution.parse(b"acc = 93 - acc")[0], 8), 85)
        self.assertEqual(solution.run(solution.parse(b"acc = acc + 10 if acc < 100")[0], 90), 100)
        self.assertEqual(solution.run(solution.parse(b"acc = acc + 10 if acc < 100")[0], 100), 100)

    def test_part1(self):
        self.assertEqual(solution.part1(solution.parse(EXAMPLE)), 3545)

    def test_part2(self):
        data = solution.parse(EXAMPLE)
        self.assertEqual(solution.part2(data), 40)
        listed = ("412, 415, 416, 421, 422, 423, 424, 429, 430, 433, 438, 441, 442, 447, "
                  "448, 449, 450, 455, 456, 459, 460, 463, 464, 469, 470, 471, 472, 477, "
                  "478, 481, 486, 489, 490, 495, 496, 497, 498, 503, 504, 507")
        values = [v for lo, hi in solution.preimages(data, 2026) for v in range(int(lo), int(hi) + 1)]
        self.assertEqual(", ".join(map(str, values)), listed)

    def test_part2_brute_force(self):
        program = solution.parse(EXAMPLE)[0]
        count = sum(solution.run(program, a) == 2026 for a in range(-100_000, 100_001))
        self.assertEqual(count, 40)

    def test_random_programs_brute_force(self):
        rng = random.Random(12345)
        for _ in range(300):
            scale = rng.choice([3, 7, 40, 3000])
            lines = []
            for _ in range(rng.randint(1, 14)):
                x = rng.randint(-scale, scale)
                s = f"acc = acc + {x}" if rng.random() < 0.5 else f"acc = {x} - acc"
                if rng.random() < 0.66:
                    s += f" if acc {rng.choice('<>')} {rng.randint(-scale, scale)}"
                lines.append(s)
            data = solution.parse(("\n".join(lines) + "\n").encode())
            self.assertIsNotNone(data[1])
            want = sum(solution.run(data[0], a) == 2026 for a in range(-200_000, 200_001))
            generic = sum(int(hi - lo + 1) for lo, hi in solution._generic(data[0], 2026))
            self.assertEqual(solution.part2(data), want, "\n".join(lines))
            self.assertEqual(generic, want, "\n".join(lines))

    def test_unusual_spacing_and_forced_fallback(self):
        text = EXAMPLE.replace(b"acc = acc", b"acc  =  acc")
        data = solution.parse(text)
        self.assertEqual(solution.part2(data), 40)
        self.assertEqual(solution.part1(data), 3545)
        # the general sort-and-merge path (used when the fast grammar check fails) must agree
        forced = (data[0], None)
        self.assertEqual(solution.part2(forced), 40)
        self.assertEqual(solution.part1(forced), 3545)
        self.assertEqual(solution.part2(solution._parse_general(text) and (solution._parse_general(text), None)), 40)


if __name__ == "__main__":
    unittest.main()
