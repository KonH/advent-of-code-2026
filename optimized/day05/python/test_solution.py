import unittest

import solution

EXAMPLE = b"[9] [*9] [/2] [1->9] [oct] [bksp]\n"


def press(tok, v):
    return next(iter(solution.parse(tok.encode())[0].apply([v])))


class Examples(unittest.TestCase):
    def test_buttons(self):
        for tok, v, want in [("[3]", 0, 3), ("[3]", 3, 33), ("[*11]", 123, 1353), ("[/7]", 118, 16), ("[1->8]", 101, 808),
                             ("[0->8]", 0, 8), ("[oct]", 123, 173), ("[bksp]", 26, 2), ("[1->0]", 10, 0),
                             ("[12->3]", 1212, 33)]:
            self.assertEqual(press(tok, v), want, (tok, v))

    def test_examples(self):
        b = solution.parse(EXAMPLE)
        self.assertEqual(len(solution.reachable(b, 3)), 22)
        self.assertEqual(solution.part1(b), 4268)
        self.assertEqual(solution.part2(b), 35332647)

    def test_bounds_are_exact(self):
        # a screen value is kept by the prefix rule iff its result fits the screen
        for b in solution.parse(b"[7] [*3] [/7] [3->5] [0->9] [oct] [bksp] [12] [12->345]"):
            res = list(b.apply(range(10000)))
            if b.bound >= 0:
                self.assertEqual([v for v in range(10000) if res[v] <= 9999], list(range(b.bound + 1)))
                self.assertEqual(list(b.screen(range(b.bound + 1))), res[:b.bound + 1])


if __name__ == "__main__":
    unittest.main()
