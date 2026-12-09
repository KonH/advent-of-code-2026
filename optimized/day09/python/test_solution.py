import unittest

import solution

EXAMPLES = [
    ("Example1", b"...#..\n......\nF...F.\nL..7..\n......\n...#..\n", 290521, 662985),
    ("Example2", b"F-7\n|#|\nL-J\n", 50104, 50104),
    ("Example3", b"..........\n.|.F..|...\n..|....-..\n...L.F-..J\nL...#...-.\n.....-...|\n..7#L..|..\n|.........\n..||..-.-.\n..........\n", 1853455, 2663193),
    ("Example3 CRLF", b"..........\r\n.|.F..|...\r\n..|....-..\r\n...L.F-..J\r\nL...#...-.\r\n.....-...|\r\n..7#L..|..\r\n|.........\r\n..||..-.-.\r\n..........", 1853455, 2663193),
    ("Example2 no final newline", b"F-7\n|#|\nL-J", 50104, 50104),
]


class Examples(unittest.TestCase):
    def test_part1(self):
        for name, text, want, _ in EXAMPLES:
            with self.subTest(name):
                self.assertEqual(solution.part1(solution.parse(text)), want)

    def test_part2(self):
        for name, text, _, want in EXAMPLES:
            with self.subTest(name):
                self.assertEqual(solution.part2(solution.parse(text)), want)


if __name__ == "__main__":
    unittest.main()
