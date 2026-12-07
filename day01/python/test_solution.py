import unittest

import solution

EXAMPLE = "57 57 55 57 76 78 57 45 43 78 43 76 43 78 57 45 57 76 43 43 76".replace(" ", "\n")


class Examples(unittest.TestCase):
    def test_part1(self):
        self.assertEqual(solution.part1(solution.parse(EXAMPLE)), 186276)

    def test_part2(self):
        self.assertEqual(solution.part2(solution.parse(EXAMPLE)), 193050)


if __name__ == "__main__":
    unittest.main()
