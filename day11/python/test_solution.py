import unittest

import solution

EXAMPLE = """\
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


class Examples(unittest.TestCase):
    def test_statement_snippets(self):
        self.assertEqual(solution.run(solution.parse("acc = acc + -3"), 11), 8)
        self.assertEqual(solution.run(solution.parse("acc = 93 - acc"), 8), 85)
        self.assertEqual(solution.run(solution.parse("acc = acc + 10 if acc < 100"), 90), 100)
        self.assertEqual(solution.run(solution.parse("acc = acc + 10 if acc < 100"), 100), 100)

    def test_part1(self):
        self.assertEqual(solution.part1(solution.parse(EXAMPLE)), 3545)


    def test_part2(self):
        self.assertEqual(solution.part2(solution.parse(EXAMPLE)), 40)
        listed = ("412, 415, 416, 421, 422, 423, 424, 429, 430, 433, 438, 441, 442, 447, "
                  "448, 449, 450, 455, 456, 459, 460, 463, 464, 469, 470, 471, 472, 477, "
                  "478, 481, 486, 489, 490, 495, 496, 497, 498, 503, 504, 507")
        values = [v for lo, hi in solution.preimages(solution.parse(EXAMPLE), 2026)
                  for v in range(int(lo), int(hi) + 1)]
        self.assertEqual(", ".join(map(str, values)), listed)

    def test_part2_brute_force(self):
        program = solution.parse(EXAMPLE)
        count = sum(solution.run(program, a) == 2026 for a in range(-100_000, 100_001))
        self.assertEqual(count, 40)


if __name__ == "__main__":
    unittest.main()
