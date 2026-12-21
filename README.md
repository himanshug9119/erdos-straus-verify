# erdos-straus-verify

A fast, independently audited C++17 engine for checking the **Erdős–Straus conjecture** up to a bound, together with the data from our runs and everything you need to push it further.

> **Conjecture (Erdős–Straus, 1948, open).** For every integer n ≥ 2 there are positive integers x, y, z with
>
> &nbsp;&nbsp;&nbsp;&nbsp;**4/n = 1/x + 1/y + 1/z**

No finite computation can prove this. What computation can do is confirm that **no counterexample exists below a bound N**. This repository does that for every n ≤ N.

## Status

| Range | Engine | Result |
|---|---|---|
| [2, 10¹⁵] | v8 (mod 840) **and** v9 (mod 2520), two independent runs | 0 failures |
| [10¹⁵, 10¹⁶] | v9 | 0 failures (90 shards) |
| [10¹⁶, 10¹⁷] | v9 | 0 failures (180 shards) |

**Every n in [2, 10¹⁷] is verified**: 290 v9 shards tile the range with no gap or overlap, 0 failures, about 14.9 hours of compute on one 24-thread server. Details and per-run tables: [`docs/RESULTS.md`](docs/RESULTS.md).

### Where this sits in the literature

| Bound | Who |
|---|---|
| 10¹⁴ | A. Swett, 1999 |
| 10¹⁷ | S. E. Salez, 2014, [arXiv:1406.6307](https://arxiv.org/abs/1406.6307) |
| **10¹⁸** (current record) | S. Mihnea & B. C. Dumitru, Aug 2025, [arXiv:2509.00128](https://arxiv.org/abs/2509.00128) |

**This work is an independent replication**, with separately written code, of Salez's bound of 10¹⁷. It is **not** a new record. We publish it because:

- the engine is fast (≈ 1.9 × 10¹² integers/s on one 24-thread server) and fully reproducible;
- it ships with an **independent audit** (exact GMP re-checks, an independent prime sieve and a mutation test) that anyone can rerun;
- extending past 10¹⁸ is mostly a matter of compute. See [Going further](#going-further).

## Quick start

```bash
# build (Linux / x86-64; on Apple Silicon use -mcpu=native instead of -march=native)
c++ -std=c++17 -O3 -march=native -Wall -Wextra -pthread \
    -DQ_SIEVE=37 -DQ_FILT=450 src/es_v9.cpp -o es_v9

# check one window: ./es_v9 <lo> <hi> [label] [threads] [--csv]
./es_v9 1000000000000000 1005000000000000 bench 8
# expected, on any machine:
#   mr=752661 primes=236622 (S2=2760, >128b=869, max_dig=57, max_dx=15) FAILS=0
# one-line check:
./es_v9 1000000000000000 1005000000000000 check 8 | grep -q 'mr=752661 primes=236622 (S2=2760, >128b=869, max_dig=57, max_dx=15) FAILS=0' && echo CHECK OK

# long, resumable, sharded run with a CSV row per shard
python3 scripts/run_range.py ./es_v9 <start_lo> <end_hi> <shard_size> <threads> results.csv

# merge CSVs, check for gaps or overlaps, re-verify reported equations
python3 scripts/merge_and_audit.py data/results_*.csv
```

The counts in the expected output are deterministic. Matching them is the first check that your build is correct.

## Audit

```bash
audit/run_audit.sh 4              # four sample windows, needs GMP (libgmp-dev / brew install gmp)
MUTATION=1 audit/run_audit.sh 4   # plants a wrong sieve rule; the audit must catch it
```

Each window checks that **(a)** every reported solution is exact (GMP), **(b)** every prime the sieve eliminated has an explicit, exactly verified solution, and **(c)** solved + eliminated primes equal an independent sieve's count, so nothing was skipped. Results and limitations: [`docs/AUDIT.md`](docs/AUDIT.md).

## Repository layout

```
src/        es_v9.cpp (current engine, mod 2520), es_research.cpp (v8, mod 840)
scripts/    run_range.py, run_sweep.py, merge_and_audit.py, analyze.py, plot_1qt.py
audit/      es_v9_audit.cpp (GMP-checking build), count_hard_primes.c (independent sieve),
            make_audit.py (how the audit build was derived), run_audit.sh
data/       shard CSVs and raw run logs
docs/       METHOD.md, AUDIT.md, RESULTS.md, HISTORY.md
```

## Going further

Measured throughput of the unchanged v9 engine:

| Machine | Threads | Speed (integers/s) | [10¹⁷, 10¹⁸] would take |
|---|---|---|---|
| 24-thread Linux server (g++ 11.4) | 22 | ≈ 1.9 × 10¹² | ≈ 5.5 days |
| MacBook Air M4 (fanless, 2-minute test at 1.5 × 10¹⁸) | 8 | ≈ 6.6 × 10¹¹ | ≈ 16 days (more if it throttles) |

- **Tested scale.** The audit covers windows up to 10¹⁷. A 1.5 × 10¹⁸ benchmark ran with 0 failures and a largest denominator of 70 digits (the `u256` limit is 77). Above that, read the overflow notes in [`docs/METHOD.md`](docs/METHOD.md#limits) first. A genuinely new record means going past 10¹⁸.
- **Around 1.8 × 10¹⁹ (2⁶⁴)** the 64-bit design ends, and the engine would need 128-bit candidates.
- Before claiming anything, run `audit/run_audit.sh` on sample windows **at your target scale** and publish the CSVs.

Shards are independent, so several machines can split a range. Give each machine its own `[lo, hi]`, then merge the CSVs with `merge_and_audit.py`, which reports any gap or overlap.

## How this was built

The engine was developed iteratively with AI assistants (Google Gemini in AI Studio, then Claude for the independent review and audit). [`docs/HISTORY.md`](docs/HISTORY.md) records the versions, the bugs found along the way, and the claims that were later corrected.

## License

MIT, see [LICENSE](LICENSE).
