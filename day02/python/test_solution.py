import unittest

import solution


class Examples(unittest.TestCase):
    def test_part1(self):
        for prog, want in [("obbvb", 16), ("roygbv", 11), ("vbgyor", 30), ("vvvvvv", 35)]:
            self.assertEqual(solution.part1(solution.parse(prog)), want, prog)

    def test_part2(self):
        for prog, want in [("rybryb", 32), ("vrvbvg", 33), ("groovyyoyo", 55), ("roygbvroygbvroygbv", 103)]:
            self.assertEqual(solution.part2(solution.parse(prog)), want, prog)


if __name__ == "__main__":
    unittest.main()
