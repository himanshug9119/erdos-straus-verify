# History

How the engine got here, including mistakes, because they're useful to anyone building something similar.

## Versions

| Version | Idea | Reached | Lesson |
|---|---|---|---|
| v1 | Full prime sieve + smallest-prime-factor table, divisor search per hard prime | 10⁸ | `y`, `z` overflowed `uint64` from p ≈ 1.48×10⁷. The exact verifier flagged 6,097 false "failures", fixed with 128-bit integers |
| v2–v3 | Mod-840 wheel + Elsholtz–Tao Type I/II rules + Pollard–Brent fallback | 10¹¹ | Three solutions near 8.5–9.5×10¹⁰ needed 39–40-digit denominators, beyond 128 bits, so we added `u256` |
| v4–v5 | **Inverted sieve:** kill residues mod q directly in a bitmap (whether n is prime doesn't matter), test primality only on survivors | 10¹² | About 200× throughput; a cache-resident 32 KB bitmap |
| v6–v7 | Rules from all multiple-of-4 divisors of 840; precomputed W₂₃ wheel; multiply-high post-filter | 10¹³ (sandbox) | Optimal split between bitmap and post-filter found by sweeping (Q_SIEVE, Q_FILT) |
| v8 (`es_research.cpp`) | C++17 port, any thread count, CSV output, resumable shard runner | [2, 10¹⁵] on the server | |
| v9 (`es_v9.cpp`) | Lift to 18 classes mod 2520 → divisors of 2520 (multiples of 9) give more rules | [2, 10¹⁶]+ | 2.5× fewer survivors at equal flags |

## Claims made during development that were later corrected

An independent review compiled the code, re-ran it and audited it (see AUDIT.md). It found that the engine was correct, but several claims made along the way were not:

1. **"Matching / beating the record at 10¹⁷."** Wrong. Mihnea & Dumitru (2025) had already reached 10¹⁸. Everything here is a replication.
2. **"~16 years to reach 10¹⁸."** Off by about 1000×. At 1.9×10¹², [10¹⁷, 10¹⁸] takes about 5.5 days.
3. **"Verified windows at 10¹⁶–10¹⁸."** Seven trillion-wide windows had been described as going beyond the record. Windows are samples, not a verified bound.
4. **"audit=OK means the shard is audited."** It re-checks 2 equations per shard. The real guarantees are the engine logic, the gap check and the separate audit.
5. **"A prime-number-theorem cross-check proves no blocks were dropped."** It can't. Only the gap/overlap check does.
6. **"χ² shows extreme Mordell-class asymmetry (p < 10⁻³⁰⁰)."** This is an artifact of which rules the sieve has per class, not a property of primes.
7. **"A p⁴ scaling law (R² = 0.997)."** It follows from the Type II construction, so it's a sanity check, not a discovery.
8. **Rule counts.** "4,996 proven rules" is correct for the 41/500 build only. The count depends on flags (4,496 at 37/450). "Proven" means checked on one instance at startup.
9. **An unsourced theoretical bound** on counterexamples was stated without citation and removed.
10. **`merge_and_audit.py` always printed "Verified range: [2, …]"**, even when it had just reported a gap. It now prints the range it actually covers and makes no range claim if shards don't tile.

The engine was developed iteratively with Google Gemini (AI Studio), then reviewed and audited with Claude. All numbers in this repository were re-derived from code runs and logs.
