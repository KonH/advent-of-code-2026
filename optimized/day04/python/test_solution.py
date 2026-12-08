import random
import unittest

import solution

EXAMPLE = b"rgbrgbrgbr\n?rv\no??v???y\n??bg?v??\n??b?????\n???\n"
EXAMPLE2 = b"rro??\n?g\n?g???\n??r?????\n??g?\n??\nyy?v?o\n???v\nb?g??\n?y??v?or\n????r?o\n??\n?????\n?r??v?r\n"


def brute(text: bytes) -> int:
    n = len(text)
    for p in range(1, n):
        if all(text[i] == 63 or text[j] == 63 or text[i] == text[j] for i in range(n) for j in range(i + p, n, p)):
            return p
    return max(n, 1)


class Examples(unittest.TestCase):
    def test_examples(self):
        lines = solution.parse(EXAMPLE)
        self.assertEqual([solution.part1([l]) for l in lines], [3, 2, 5, 4, 1, 1])
        self.assertEqual(solution.part1(lines), 16)
        self.assertEqual(solution.part2(solution.parse(EXAMPLE2)), 16)
        self.assertEqual(solution.part1(solution.parse(b"r?b\n")), 3)

    def test_random_against_brute_force(self):
        rnd = random.Random(12345)
        many, many_want = [], 0
        for t in range(400):
            short = t >= 200
            n = 1 + rnd.randrange(12 if short else 400)
            period = 1 + rnd.randrange(6 if short else 150)
            base = [rnd.choice(b"roygbv") for _ in range(period)]
            text = bytes(63 if rnd.randrange(100) < (50 if short else 80) else
                         rnd.choice(b"roygbv") if rnd.randrange(100) < 2 else base[i % period] for i in range(n))
            if short:
                many.append(text)
                many_want += brute(text)
            else:
                self.assertEqual(solution.part2(solution.parse(text)), brute(text), text)
        self.assertEqual(solution.part1(solution.parse(b"\n".join(many))), many_want)


if __name__ == "__main__":
    unittest.main()
