import unittest

import solution

EXAMPLE = """\
Room "T":

92tt9
2929t
TTt2T
ttt29
99t9t

##.##
##..#
..#..
#...#
##.##


Room "t":

t9tt9
9t2tt
t9t9t
tt22t
9tt29

##.##
##..#
..#..
#..##
##.##


Room "9":

92229
ttt9t
t2ttt
t9t29
9tt9t

##.##
###.#
..#..
#.###
##.##


Room "2":

92299
222t2
222t2
9t222
29229

##.##
#..##
..#..
##..#
##.##
"""


class Examples(unittest.TestCase):
    def test_no_expansion(self):
        # the 25x25 map from the statement
        self.assertEqual(solution.solve(solution.parse(EXAMPLE), 0), 40)

    def test_small_expansions_match_brute_force(self):
        # 125x125, 625x625 and 3125x3125 maps, checked by a plain BFS over the expanded map (see the Go tests)
        rooms = solution.parse(EXAMPLE)
        self.assertEqual([solution.solve(rooms, e) for e in (1, 2, 3)], [222, 1168, 6006])

    def test_part1(self):
        self.assertEqual(solution.part1(solution.parse(EXAMPLE)), 19472200)

    def test_mundane_doors(self):
        room = solution.parse(EXAMPLE)["T"]
        self.assertEqual(solution.mundane_distances(room.walls)[solution.LEFT][solution.RIGHT], 6)


if __name__ == "__main__":
    unittest.main()
