#!/usr/bin/env bash
#
# mayhem/test.sh — RUN this repo's OWN functional test suite (already built by mayhem/build.sh).
# exit 0 = pass. EDIT per repo. PATCH-grade oracle: after an agent patches the source, the grader
# rebuilds (build.sh) then runs this. DELETE this file if the repo has no meaningful tests.
#
# IMPORTANT:
#  * Must assert BEHAVIOR/OUTPUT, not just exit status. The oracle has to check asserted values /
#    golden-output diffs / known-answer results — so a PATCH that "fixes" a bug by making the program
#    exit(0) (or any no-op) FAILS here. Running inputs and checking only "exit 0 / didn't crash" is
#    NOT a functional test (it's trivially reward-hackable) — use the project's real assertion suite.
#  * Do NOT build here — mayhem/build.sh already compiled the test suite (with the project's normal
#    flags). This script only RUNS the pre-built tests and reports counts. If the test runner is
#    missing, that's a build.sh bug — fail loudly rather than silently rebuilding.
#  * REQUIRED OUTPUT — a CTRF (https://ctrf.io) summary so Mayhem/the PATCH grader reads the counts:
#      - writes a CTRF JSON report to ${CTRF_REPORT:-$SRC/ctrf-report.json}, and
#      - prints a one-line `CTRF {...}` marker to stdout (same JSON, compact).
#    Only `results.summary` (with tests/passed/failed/pending/skipped/other) is required.
#    Use the emit_ctrf helper below; it computes tests = passed+failed+skipped and sets the exit
#    code (0 iff failed==0). Map your framework's output to passed/failed/skipped.
set -uo pipefail
[ -n "${SOURCE_DATE_EPOCH:-}" ] || unset SOURCE_DATE_EPOCH
: "${MAYHEM_JOBS:=$(nproc)}"   # build parallelism; env-overridable, falls back to nproc (use -j"$MAYHEM_JOBS")
cd "$SRC"

# emit_ctrf <tool> <passed> <failed> [skipped] [pending] [other]
# Writes a CTRF report (file + stdout `CTRF {...}` marker) and returns non-zero iff failed>0.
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

O="$SRC/mayhem/out/test"
FX="$SRC/mayhem/oracle/fixtures"
for b in http_parser_test dmp_test cmark_render ucd_detect; do
  [ -x "$O/$b" ] || { echo "missing $O/$b — run mayhem/build.sh first" >&2; emit_ctrf liteide-oracle 0 1; exit 1; }
done
passed=0; failed=0
ok()  { passed=$((passed + 1)); echo "PASS $1"; }
bad() { failed=$((failed + 1)); echo "FAIL $1"; }

# 1) upstream http-parser unit test (liteidex/src/3rdparty/qjsonrpc/src/http-parser/test.c):
#    asserts parsed fields of every request/response fixture; prints "requests okay" at the end.
out=$("$O/http_parser_test" 2>&1); rc=$?
if [ $rc -eq 0 ] && grep -q '^requests okay$' <<<"$out"; then ok http_parser_test; else bad "http_parser_test (rc=$rc)"; fi

# 2) upstream diff_match_patch unit tests (diff_match_patch_test.cpp): one "<case> OK" line per
#    assertion, "<case> FAIL" + stop on the first mismatch, "All tests passed." at the end.
out=$("$O/dmp_test" 2>&1)
n_ok=$(grep -c ' OK$' <<<"$out" || true)
n_fail=$(grep -c ' FAIL$' <<<"$out" || true)
passed=$((passed + n_ok)); failed=$((failed + n_fail))
if grep -q '^All tests passed\.$' <<<"$out" && [ "$n_ok" -ge 100 ]; then echo "PASS dmp_test ($n_ok cases)"; else bad "dmp_test (ok=$n_ok fail=$n_fail)"; grep 'FAIL' <<<"$out" | head; fi

# 3) cmark-gfm known answer: GFM document rendered as LiteIDE's preview does, vs. golden HTML.
if "$O/cmark_render" "$FX/gfm.md" | cmp -s - "$FX/gfm.html"; then ok cmark_gfm_html; else bad cmark_gfm_html; fi

# 4) libucd known answers: the charset detected for each fixture.
while read -r f want; do
  got=$("$O/ucd_detect" "$FX/$f" 2>/dev/null || true)
  if [ "$got" = "$want" ]; then ok "ucd $f=$want"; else bad "ucd $f: want $want got '$got'"; fi
done < "$FX/charsets.txt"

emit_ctrf liteide-oracle "$passed" "$failed" 0
