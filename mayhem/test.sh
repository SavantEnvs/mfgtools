#!/usr/bin/env bash
#
# mayhem/test.sh — run the libuuu known-answer self-test built by mayhem/build.sh
# (mayhem/selftest.cpp: zip/tar listings, script version check, unknown-command
# error, dry command dispatch, config table, gz auto-detect). Upstream ships no test suite.
set -uo pipefail
[ -n "${SOURCE_DATE_EPOCH:-}" ] || unset SOURCE_DATE_EPOCH
SRC="${SRC:-/mayhem}"
cd "$SRC"

emit_ctrf() {
  local tool="$1" passed="$2" failed="$3" skipped="${4:-0}" pending="${5:-0}" other="${6:-0}"
  local tests=$(( passed + failed + skipped + pending + other ))
  cat > "${CTRF_REPORT:-$SRC/ctrf-report.json}" <<JSON
{
  "results": {
    "tool": { "name": "$tool" },
    "summary": {
      "tests": $tests,
      "passed": $passed,
      "failed": $failed,
      "pending": $pending,
      "skipped": $skipped,
      "other": $other
    }
  }
}
JSON
  printf 'CTRF {"results":{"tool":{"name":"%s"},"summary":{"tests":%d,"passed":%d,"failed":%d,"pending":%d,"skipped":%d,"other":%d}}}\n' \
    "$tool" "$tests" "$passed" "$failed" "$pending" "$skipped" "$other"
  [ "$failed" -eq 0 ]
}

EXPECTED=9
bin="$SRC/mayhem/build/bin/uuu_selftest"
if [ ! -x "$bin" ]; then
  echo "missing $bin — run mayhem/build.sh first" >&2
  emit_ctrf "uuu-selftest" 0 "$EXPECTED"
  exit 1
fi

out="$("$bin" "$SRC/mayhem/testdata" 2>&1)"; rc=$?
echo "$out"
passed=$(grep -c '^PASS ' <<<"$out" || true)
failed=$(grep -c '^FAIL ' <<<"$out" || true)
# checks that never reported (crash, early exit) count as failures
missing=$(( EXPECTED - passed - failed ))
[ "$missing" -gt 0 ] && failed=$(( failed + missing ))
grep -q '^SELFTEST DONE failures=0$' <<<"$out" || [ "$failed" -gt 0 ] || failed=1
[ "$rc" -eq 0 ] || [ "$failed" -gt 0 ] || failed=1
emit_ctrf "uuu-selftest" "$passed" "$failed"
