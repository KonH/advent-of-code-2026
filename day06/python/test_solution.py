import unittest

import solution

EXAMPLE = "7-8\n6-9,8\n1-4,6\n5-7,6,2\n9-2,4\n3-1\n8-3\n"


class Examples(unittest.TestCase):
    def test_part1(self):
        self.assertEqual(solution.part1(solution.parse(EXAMPLE)), 6)

    def test_part2(self):
        w = solution.parse(EXAMPLE)
        self.assertEqual(solution.place(w, [(1, 11, 20), (2, 10, 22), (3, 12, 20)], 7), (12, 22))


if __name__ == "__main__":
    unittest.main()
