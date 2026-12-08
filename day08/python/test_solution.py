import unittest

import solution

EXAMPLE = "Seed: abcde\nPassword start: 60\nPassword length: 8\n"


class Examples(unittest.TestCase):
    def test_parse(self):
        self.assertEqual(solution.parse(EXAMPLE), solution.Input("abcde", 60, 8))

    def test_extend(self):
        self.assertEqual(solution.extend("abcde", 4), "abcdeacbedccaed")
        self.assertEqual(
            solution.extend("abcde", 11),
            "abcdeacbedccaedebcaecdebcaaccdebcdeaccdebbedeaccdeacbedeaccdceacbedeacc",
        )

    def test_part1(self):
        self.assertEqual(solution.part1(solution.parse(EXAMPLE)), "dceacbed")

    def test_part2(self):
        self.assertEqual(solution.part2(solution.parse(EXAMPLE)), "edebcaac")

    def test_lookup_matches_brute_force(self):
        built = solution.extend("xyzzyq", 200)
        self.assertEqual(solution.password("xyzzyq", 1, len(built)), built)


if __name__ == "__main__":
    unittest.main()
