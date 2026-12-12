import random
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


def random_input(rng, rooms, n, p):
    """Random workshop: doorways open, interior floor with probability p."""
    alphabet = "TabcdefgXYZ"
    m = n // 2
    out = []
    for r in range(rooms):
        out.append(f'Room "{alphabet[r]}":\n')
        out += ["".join(rng.choice(alphabet[:rooms]) for _ in range(n)) for _ in range(n)]
        out.append("")
        for i in range(n):
            row = []
            for j in range(n):
                door = (i in (0, n - 1) and j == m) or (j in (0, n - 1) and i == m)
                border = i in (0, n - 1) or j in (0, n - 1)
                row.append("." if door or (not border and rng.random() < p) else "#")
            out.append("".join(row))
        out.append("\n")
    return "\n".join(out).encode()


class TestDay12(unittest.TestCase):
    def test_example(self):
        rooms = solution.parse(EXAMPLE.encode())
        # 25x25 .. 3125x3125: checked by a plain BFS over the expanded map in the baseline Go tests
        for k, want in enumerate([40, 222, 1168, 6006]):
            self.assertEqual(solution.solve(rooms, k), want)
        self.assertEqual(solution.part1(rooms), 19472200)
        self.assertEqual(solution.solve_reference(rooms, solution.EXPANSIONS), 19472200)

    def test_crlf_and_indentation(self):
        text = EXAMPLE.replace("\n", "\r\n  ").encode()
        self.assertEqual(solution.part1(solution.parse(text)), 19472200)

    def test_random_against_reference(self):
        rng = random.Random(12)
        for trial in range(200):
            rooms, n = 1 + trial % 5, 3 + 2 * (trial % 3)
            inp = solution.parse(random_input(rng, rooms, n, 0.45 + 0.08 * (trial % 7)))
            for k in range(8 if n <= 5 else 4):
                self.assertEqual(solution.solve(inp, k), solution.solve_reference(inp, k), (trial, k))

    def test_walled_doorway_falls_back(self):
        text = EXAMPLE.replace("##.##\n##..#\n..#..\n#...#", "#####\n##..#\n..#..\n#...#", 1).encode()
        inp = solution.parse(text)
        self.assertEqual(solution.solve(inp, 2), solution.solve_reference(inp, 2))


if __name__ == "__main__":
    unittest.main()
