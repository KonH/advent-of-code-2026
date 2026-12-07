import unittest

import solution

EXAMPLE = "[9] [*9] [/2] [1->9] [oct] [bksp]\n"


class Examples(unittest.TestCase):
    def test_part1(self):
        self.assertEqual(len(solution.reachable(solution.parse(EXAMPLE), 3)), 22)
        self.assertEqual(solution.part1(solution.parse(EXAMPLE)), 4268)

    def test_part2(self):
        self.assertEqual(solution.part2(solution.parse(EXAMPLE)), 35332647)


if __name__ == "__main__":
    unittest.main()
