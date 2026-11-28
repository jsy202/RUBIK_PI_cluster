#!/usr/bin/env bash
# Regression check for the long-run latency defect (tests/tst_flushcost).
# Expectation: FAIL on the defective copy, PASS on the fixed copy and on the current application.
# Run inside the rubik-verify image with the repository mounted at /src:
#   docker run --rm -u "$(id -u):$(id -g)" -v "$PWD":/src:ro -v "$PWD/validation/blind_diagnosis/results":/out \
#       rubik-verify bash /src/validation/blind_diagnosis/run_regression.sh
set -u
SRC=${SRC:-/src}
OUT=${OUT:-/out}
BD=$SRC/validation/blind_diagnosis
status=0
: > "$OUT/regression_run.txt"
for target in "current_app:$SRC:PASS" "defective_copy:$BD/app_seeded:FAIL" "fixed_copy:$BD/work/app_fixed:PASS"; do
    IFS=: read -r name dir expect <<<"$target"
    work=/tmp/regression_$name
    mkdir -p "$work" && cd "$work"
    qmake APP_SRC="$dir" "$SRC/tests/tst_flushcost/tst_flushcost.pro" >/dev/null 2>&1 && make -j4 >/dev/null 2>&1
    log=$(QT_QPA_PLATFORM=offscreen ./tst_flushcost 2>&1)
    if grep -q " 0 failed" <<<"$log"; then got=PASS; else got=FAIL; fi
    ms=$(grep -o 'after 300000 samples [0-9.e-]*' <<<"$log" | awk '{print $4}')
    line="$name: expected $expect, got $got, slowest flush after 300000 samples = ${ms} ms"
    echo "$line" | tee -a "$OUT/regression_run.txt"
    [ "$got" = "$expect" ] || status=1
done
[ $status -eq 0 ] && echo "regression check OK" | tee -a "$OUT/regression_run.txt" || echo "regression check MISMATCH" | tee -a "$OUT/regression_run.txt"
exit $status
