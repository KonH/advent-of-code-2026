import unittest

import solution

PART1 = [("#...#/...../...../...../#...#", 1), (".#..#/...../...../.#..#/.....", 1), ("#..#/.##./.##./#..#", 2),
         ("#...#../......./..#...#/......./#...#../......./..#...#", 2), ("#.#.#/...../#.#.#/...../#.#.#", 5),
         ("#####/#####/#####/#####/#####", 30)]
PART2 = [("#...#/...../...../...../#...#", 1), (".#.../....#/...../#..../...#.", 1),
         ("....#../......./#....../......./......#/......./..#....", 1),
         ("#..#..#/......./......./#..#..#/......./......./#..#..#", 6),
         ("..#..../....#../.#....#/...#.../#....#./..#..../....#..", 6), ("#.###/.##.#/##.##/.#.#./.##.#", 5),
         ("#######/#######/#######/#######/#######/#######/#######", 196)]


def grid(m):
    return solution.parse(m.replace("/", "\n").encode())


class Examples(unittest.TestCase):
    def test_part1(self):
        for m, want in PART1:
            self.assertEqual(solution.part1(grid(m)), want, m)

    def test_part2(self):
        for m, want in PART2:
            self.assertEqual(solution.part2(grid(m)), want, m)

    def test_full_grid(self):
        n = 40
        g = grid("/".join(["#" * n] * n))
        self.assertEqual(solution.part1(g), sum((n - s) ** 2 for s in range(1, n)))
        self.assertEqual(solution.part2(g), sum((n - s) ** 2 * s for s in range(1, n)))


if __name__ == "__main__":
    unittest.main()
