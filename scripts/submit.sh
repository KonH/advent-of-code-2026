#!/usr/bin/env bash
# Usage: scripts/submit.sh <day> <level 1|2> <answer>
# Submits once and prints a one-word verdict: CORRECT | WRONG | TOO_SOON <seconds> | ALREADY_DONE | UNKNOWN
source "$(dirname "$0")/common.sh"
N=$(day_num "$1"); LEVEL="$2"; ANSWER="$3"
RESP=$(aoc_curl -X POST --data-urlencode "level=$LEVEL" --data-urlencode "answer=$ANSWER" \
  "https://adventofcode.com/$YEAR/day/$N/answer")
TEXT=$(printf '%s' "$RESP" | python3 -c 'import sys,re,html;s=sys.stdin.read();m=re.search(r"<article>(.*?)</article>",s,re.S);print(html.unescape(re.sub(r"<[^>]+>","",m.group(1))) if m else s[:500])')
echo "$TEXT" >&2
if   grep -q "That's the right answer" <<<"$TEXT"; then echo CORRECT
elif grep -q "not the right answer" <<<"$TEXT"; then echo WRONG
elif grep -q "answer too recently" <<<"$TEXT"; then
  echo "TOO_SOON $(grep -oE '([0-9]+m )?[0-9]+s left' <<<"$TEXT" | awk '{s=0; for(i=1;i<=NF;i++){if($i~/m$/)s+=60*$i; else if($i~/s$/)s+=$i} print s}')"
elif grep -q "Did you already complete it" <<<"$TEXT"; then echo ALREADY_DONE
else echo UNKNOWN; fi
