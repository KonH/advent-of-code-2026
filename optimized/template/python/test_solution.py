import unittest

import solution


class Examples(unittest.TestCase):
    @unittest.skip("TODO: add the puzzle example")
    def test_part1(self):
        self.assertEqual(solution.part1(solution.parse(b"")), 0)


if __name__ == "__main__":
    unittest.main()
