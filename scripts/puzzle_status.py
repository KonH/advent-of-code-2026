#!/usr/bin/env python3
"""Print solved parts and accepted answers found on a downloaded AoC day page.
Usage: puzzle_status.py <day.html> [--text]   (--text also dumps the puzzle text for local reading)"""
import html, re, sys
s = open(sys.argv[1], encoding="utf-8").read()
answers = re.findall(r"Your puzzle answer was <code>(.*?)</code>", s)
articles = re.findall(r"<article class=\"day-desc\">(.*?)</article>", s, re.S)
print(f"parts_visible={len(articles)} parts_solved={len(answers)}")
for i, a in enumerate(answers, 1):
    print(f"accepted_part{i}={html.unescape(a)}")
if "--text" in sys.argv:
    for a in articles:
        print(html.unescape(re.sub(r"<[^>]+>", "", a)))
