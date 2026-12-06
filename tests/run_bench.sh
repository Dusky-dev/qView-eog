#!/bin/bash
# Runs the viewer bench several times and prints the median of each number.
# Usage: tests/run_bench.sh [build-dir] [runs]
# Build in Release with -DBUILD_TESTS=ON first. Compare runs only on the same machine.
set -euo pipefail

BUILD_DIR="${1:-build}"
RUNS="${2:-5}"
BENCH="$BUILD_DIR/tests/viewerbench"
OUT="$(mktemp)"
trap 'rm -f "$OUT"' EXIT

for _ in $(seq "$RUNS"); do
    QT_QPA_PLATFORM="${QT_QPA_PLATFORM:-offscreen}" "$BENCH" 2>&1 | grep -o 'BENCH .*' >> "$OUT"
done

awk '{ key = $2; unit[key] = $4; vals[key] = vals[key] " " $3; if (!(key in order)) order[key] = ++n }
     END {
         for (k in order) names[order[k]] = k
         for (i = 1; i <= n; i++) {
             k = names[i]; m = split(substr(vals[k], 2), v, " ")
             # simple sort for the median
             for (a = 1; a <= m; a++) for (b = a + 1; b <= m; b++) if (v[b] + 0 < v[a] + 0) { t = v[a]; v[a] = v[b]; v[b] = t }
             printf "%-34s %10.2f %s  (n=%d)\n", k, v[int((m + 1) / 2)], unit[k], m
         }
     }' "$OUT"
