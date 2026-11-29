#!/bin/sh
# Repeat the FS-UAE bisection until the hybrid build reaches the intro:
# every culprit goes to c_skip.txt.
cd "$(dirname "$0")/.." || exit 1
for round in 1 2 3 4 5 6; do
  python3 -I tools/ghidra2c.py > /dev/null      # full c_funcs.txt for this round
  python3 -u tools/bisect_uae.py > build/bisect_$round.log 2>&1
  c=$(grep "^culprit " build/bisect_$round.log | awk '{print $2}')
  if [ -z "$c" ]; then echo "round $round: no culprit"; tail -2 build/bisect_$round.log; break; fi
  echo "$c   # FS-UAE bisection" >> c_skip.txt
  echo "round $round: culprit $c"
done
python3 -I tools/ghidra2c.py | tail -1
