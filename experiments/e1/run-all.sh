#!/usr/bin/env bash
# Run all E1 runs sequentially, then summarise.
set -u
here="$(cd "$(dirname "$0")/../.." && pwd)"
for n in 1 2 3 4 5; do "$here/experiments/e1/run-e1.sh" pause $n; done
for n in 1 2 3 4 5; do "$here/experiments/e1/run-e1.sh" reset $n; done
python3 "$here/experiments/e1/summarize.py" "$here/run" "$here/results/e1.json"
