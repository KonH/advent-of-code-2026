import unittest

import solution

EXAMPLE = """\
###################
#@#...#@....#@....#
#.#.#.#.###.#.#####
#...#.#.#.#.#.#...#
#.#####.#.#.#.#.#.#
#....S#...#S#...#S#
###################

#########################
#@..#.#@....#@..#.#@....#
#.###.#.#####.#.#.#####.#
#.....#.#...#.#.#.#.#...#
#####.#.#.###.###.#.#.###
#....S#....S#....S#....S#
#########################

#########################
#@..#...#@....#.#@......#
#.#.#.#.#.#####.#.#.#####
#.#...#.#.#.....#.#.....#
#.#######.#.###.#.#####.#
#...#...#.#...#.#.#...#.#
#.#.#.###.###.#.#.###.#.#
#.#....S#.....#S#...#..S#
#########################
"""


class Examples(unittest.TestCase):
    def test_region_costs(self):
        self.assertEqual([solution.region_cost(r) for r in solution.parse(EXAMPLE)], [28, 36, 48])

    def test_part1(self):
        self.assertEqual(solution.part1(solution.parse(EXAMPLE)), 48384)

    def test_broadcast_costs(self):
        self.assertEqual([solution.broadcast_cost(r) for r in solution.parse(EXAMPLE)], [21, 16, 34])

    def test_part2(self):
        self.assertEqual(solution.part2(solution.parse(EXAMPLE)), 21 * 16 * 34)

    def test_shared_maze_uses_general_path(self):
        shared = "######\n#@.@S#\n#S####\n######\n"
        self.assertEqual(solution.part1(solution.parse(shared)), 2)


if __name__ == "__main__":
    unittest.main()
