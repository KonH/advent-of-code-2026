import unittest

import solution

EXAMPLE = """A is at 10606,13707
B is +17,-161 from A
C is -91,+60 from D
E is at 10379,13888
G is +0,-0 from H
SHOVEL is between F and C
F is at 9960,13817
D is between E and B
"""
# Not from the statement: X can only be found by reasoning backwards from M.
BACKWARDS = """M is between P and Q
P is +2,+0 from Q
M is at 5,5
X is -1,+3 from Q
Z is between X and UNKNOWN
"""


class Examples(unittest.TestCase):
    def test_part1(self):
        self.assertEqual(solution.part1(solution.parse(EXAMPLE)), "10185,13797")

    def test_part2_backwards(self):
        m = solution.parse(BACKWARDS)
        self.assertNotIn(m.ids["X"], solution.resolve(m))
        self.assertEqual(solution.part2(m), "3,8")


if __name__ == "__main__":
    unittest.main()
