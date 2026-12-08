import unittest

import solution


class Examples(unittest.TestCase):
    def test_part1(self):
        for prog, want in [(b"obbvb", 16), (b"roygbv", 11), (b"vbgyor", 30), (b"vvvvvv", 35), (b"ob b\nvb\n", 16)]:
            self.assertEqual(solution.part1(solution.parse(prog)), want, prog)

    def test_part2(self):
        for prog, want in [(b"rybryb", 32), (b"vrvbvg", 33), (b"groovyyoyo", 55), (b"roygbvroygbvroygbv", 103)]:
            self.assertEqual(solution.part2(solution.parse(prog)), want, prog)

    def test_long_program_matches_scalar(self):
        codes = [(i * 7 + i // 3) % 6 for i in range(1000)] + [2, 2, 2, 2, 5, 5]
        prog = bytes(b"roygbv"[c] for c in codes)
        want, prev = 0, 0
        for c in codes:
            want += (c - prev) % 6 or 6
            prev = c
        self.assertEqual(solution.part1(solution.parse(prog)), want)

    def test_rejects_unknown_letters(self):
        with self.assertRaises(ValueError):
            solution.parse(b"rox")


if __name__ == "__main__":
    unittest.main()
