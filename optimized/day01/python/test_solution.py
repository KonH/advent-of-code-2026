import unittest

import solution

EXAMPLE = b"57\n57\n55\n57\n76\n78\n57\n45\n43\n78\n43\n76\n43\n78\n57\n45\n57\n76\n43\n43\n76\n"


class Examples(unittest.TestCase):
    def test_part1(self):
        self.assertEqual(solution.part1(solution.parse(EXAMPLE)), 186276)

    def test_part2(self):
        self.assertEqual(solution.part2(solution.parse(EXAMPLE)), 193050)

    def test_one_line_and_large_ids(self):
        self.assertEqual(solution.part1(solution.parse(EXAMPLE.replace(b"\n", b" "))), 186276)
        data = b"5000 5000 70000 70000 70000 3 3 3 3 9 9"
        self.assertEqual(solution.part2(solution.parse(data)), 9 * 5000 * 70000)

    def test_fixed_width_words(self):
        data = b"".join(b"%d\n" % (int(t) * 10) for t in EXAMPLE.split())  # 3-digit records -> word path
        self.assertIs(type(next(iter(solution.parse(data)))), int)
        self.assertEqual(solution.part1(solution.parse(data)), 186276 * 1000)
        self.assertEqual(solution.part2(solution.parse(data)), 193050 * 1000)

    def test_ties_with_third(self):
        data = b"1 1 1 2 2 3 3 4 4 5"  # counts 3,2,2,2,1: ties at the third place -> smallest IDs 2, 3
        self.assertEqual(solution.part1(solution.parse(data)), 1 * 2 * 3)
        self.assertEqual(solution.part2(solution.parse(data)), 5 * 2 * 3)


if __name__ == "__main__":
    unittest.main()
