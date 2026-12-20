#!/usr/bin/env bash
# Independent audit of es_v9 on sample windows.
#   1. Every solution the engine reports is re-checked exactly with GMP.
#   2. Every prime the sieve/post-filter eliminated gets an explicit Type I/II
#      witness rebuilt from scratch and checked exactly with GMP.
#   3. (solved primes + eliminated primes) must equal an independent sieve's
#      count of primes in the 6 Mordell classes mod 840 -> nothing skipped.
#
# Usage:  audit/run_audit.sh [threads] [lo hi]...
#   MUTATION=1 audit/run_audit.sh   -> builds with a deliberately wrong sieve rule;
#                                     the audit MUST report FAIL (proves it can catch bugs)
#   default windows are the four used in docs/AUDIT.md
set -euo pipefail
cd "$(dirname "$0")"

THREADS="${1:-2}"; shift || true
if [ "$#" -ge 2 ]; then WINDOWS=("$@"); else
  WINDOWS=(2 200000000
           3265878199632641 3265879199632641
           12999999000000000 13000000000000000
           99999999000000000 100000000000000000)
fi

CXX="${CXX:-c++}"; CC="${CC:-cc}"
ARCH_FLAG="-march=native"; [ "$(uname -m)" = "arm64" ] && ARCH_FLAG="-mcpu=native"
GMP_FLAGS=""
for p in /opt/homebrew /usr/local; do
  [ -f "$p/include/gmp.h" ] && GMP_FLAGS="-I$p/include -L$p/lib"
done

echo "== building audit binaries"
$CXX -std=c++17 -O2 $ARCH_FLAG -pthread -DQ_SIEVE=${QS:-37} -DQ_FILT=${QF:-450} $GMP_FLAGS \
     ${MUTATION:+-DINJECT_BUG} es_v9_audit.cpp -o es_v9_audit -lgmp
$CC -O3 $ARCH_FLAG count_hard_primes.c -o count_hard_primes -lm

status=0
set -- "${WINDOWS[@]}"
while [ "$#" -ge 2 ]; do
  lo=$1; hi=$2; shift 2
  out=$(./es_v9_audit "$lo" "$hi" audit "$THREADS" 2>&1)
  line=$(grep '^AUDIT' <<<"$out")
  fails=$(grep -o 'FAILS=[0-9]*' <<<"$out" | head -1 | cut -d= -f2)
  sol=$(grep -o 'sol_checked=[0-9]*' <<<"$line" | cut -d= -f2)
  solbad=$(grep -o 'sol_bad=[0-9]*' <<<"$line" | cut -d= -f2)
  kill=$(grep -o 'kill_checked_primes=[0-9]*' <<<"$line" | cut -d= -f2)
  killbad=$(grep -o 'kill_bad=[0-9]*' <<<"$line" | cut -d= -f2)
  indep=$(./count_hard_primes "$lo" "$hi")
  total=$((sol + kill))
  verdict=PASS
  if [ "$fails" != 0 ] || [ "$solbad" != 0 ] || [ "$killbad" != 0 ] || [ "$total" != "$indep" ]; then
    verdict=FAIL; status=1
  fi
  printf '[%s, %s]  solved=%s (bad %s)  eliminated=%s (bad %s)  total=%s  independent=%s  -> %s\n' \
         "$lo" "$hi" "$sol" "$solbad" "$kill" "$killbad" "$total" "$indep" "$verdict"
done
if [ -n "${MUTATION:-}" ]; then
  if [ $status -ne 0 ]; then echo "MUTATION TEST OK: planted bug was detected"; exit 0
  else echo "MUTATION TEST FAILED: planted bug was NOT detected"; exit 1; fi
fi
exit $status
