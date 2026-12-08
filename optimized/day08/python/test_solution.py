import random
import unittest

import solution

EXAMPLE = b"Seed: abcde\nPassword start: 60\nPassword length: 8\n"


class Examples(unittest.TestCase):
    def test_parse(self):
        self.assertEqual(solution.parse(EXAMPLE), ("abcde", 60, 8))

    def test_extend(self):
        self.assertEqual(solution.extend("abcde", 4), "abcdeacbedccaed")

    def test_part1(self):
        self.assertEqual(solution.part1(solution.parse(EXAMPLE)), "dceacbed")

    def test_part2(self):
        self.assertEqual(solution.part2(solution.parse(EXAMPLE)), "edebcaac")

    def test_ranges_match_brute_force(self):
        built = solution.extend("xyzzyq", 200)
        self.assertEqual(solution.password("xyzzyq", 1, len(built)), built)
        rng = random.Random(8)
        for _ in range(300):
            seed = "".join(rng.choice("abcdefghijklmnopqrstuvwxyz") for _ in range(rng.randint(2, 16)))
            full = solution.extend(seed, 120)
            n = rng.randrange(200)
            s = rng.randint(1, len(full) - n)
            self.assertEqual(solution.password(seed, s, n), full[s - 1:s - 1 + n])
        long_seed = "".join(rng.choice("abcdefghijklmnopqrstuvwxyz") for _ in range(300))
        full = solution.extend(long_seed, 60)
        for s in range(1, len(full) - 40, 37):
            self.assertEqual(solution.password(long_seed, s, 40), full[s - 1:s + 39])


if __name__ == "__main__":
    unittest.main()
