# Results

All runs used a 24-thread Linux server (Ubuntu 22.04, g++ 11.4) at `nice -n 10`. "Primes" means primes that **reached Stage 1**, i.e. survived the sieve, not all primes in the range. Numbers below are recomputed from the per-shard CSVs in `data/` (original files from the server) and the raw logs in `data/logs/`.

## Verified ranges

| Range | Engine (flags) | Shards | Compute time | Primes reaching Stage 1 | Stage 2 | Failures | Source |
|---|---|---|---|---|---|---|---|
| [2, 10¹⁴] | v8 (41/500) | 20 | 60 s | 9,597,623 | 76,019 | 0 | `results_100T.csv` |
| [2, 10¹⁵] | v8 (41/500) | 40 | 10.5 min | 89,658,880 | 719,810 | 0 | `results_1QT.csv` |
| [2, 10¹⁵] | v9 (31/400) | 20 | 9.4 min | 67,800,969 | 647,033 | 0 | `results_1QT_v9.csv` |
| [10¹⁵+1, 10¹⁶] | v9 (37/450), 22 thr | 90 | 80.5 min | 407,913,008 | 4,827,323 | 0 | `results_1QT_to_10QT.csv` |
| [10¹⁶+1, 10¹⁷] | v9 (37/450), 22 thr | 180 | 13.4 h | 3,836,922,251 | 45,621,406 | 0 | `results_10QT_to_100QT.csv` |
| **[2, 10¹⁷] (v9 total)** | | **290** | **14.9 h** | **4,312,636,228** | **51,095,762** | **0** | the three v9 CSVs above |

**Every n in [2, 10¹⁷] is verified**, and [2, 10¹⁵] twice, by two different engines. An independent re-check of the CSVs confirms that the 290 v9 shards tile [2, 10¹⁷] with no gap or overlap, that `span = hi − lo + 1` for every shard, that `fails = 0` everywhere, and that all 580 equations recorded in them are exact (Python `fractions`). Across the v9 runs that is 15,006,237,652 Miller–Rabin calls and 34,404,889 solutions needing more than 128 bits.

## Throughput

| Setting | Integers/s |
|---|---|
| v8, 20 threads, 1QT | ≈ 1.58 × 10¹² |
| v9 (31/400), 20 threads, 1QT | ≈ 1.77 × 10¹² |
| v9 (37/450), 22 threads, 10QT | ≈ 1.86 × 10¹² |
| v9 (37/450), 22 threads, 100QT (180 shards) | ≈ 1.86 × 10¹² |
| v9 (37/450), MacBook Air M4, 4 / 8 threads, 2-min test at 1.5×10¹⁸ | 4.7 / 6.6 × 10¹¹ |

"Integers/s" counts every integer in the range, including the 99.3% excluded for free by the mod-840 reduction. It measures range coverage, not work per candidate.

## Notable primes (each re-checked individually)

**Largest search offset.** dx = x − (⌊p/4⌋ + 1) is the offset of the smallest x with a solution. It is **only computed for primes that reach Stage 2** (about 1% of survivors), so these are records among those primes in [2, 10¹⁷], not over all primes.

| dx | p | p mod 840 | p mod 2520 |
|---|---|---|---|
| 33 | 3,265,878,699,632,641 | 1 | 841 |
| 32 | 7,684,158,680,036,281 | 121 | 1801 |
| 32 | 21,523,044,793,080,601 | 1 | 1 |
| 31 | 522,203,189,739,001 | 1 | 1681 |
| 29 | 1,971,624,260,915,401 | 1 | 841 |

For the dx = 33 prime, x = (p+3)/4 = 816,469,674,908,161 is itself prime and ≡ 1 (mod 3). With r = 3, every divisor u of x² is ≡ 1 (mod 3), so neither Type I nor Type II has a solution at dx = 0.

**Largest denominator found** (z in the solution the engine reports; other solutions may have smaller z):

| p | digits of z |
|---|---|
| 697,292,883,795,601 | 57 (largest in [2, 10¹⁵]) |
| 6,998,916,852,590,041 | 61 (largest in [2, 10¹⁶], tied with others) |
| 69,495,260,885,552,881 | 65 (largest in [2, 10¹⁷], tied with others) |

## What the statistics do and don't mean

- **Per-class survivor shares.** For example, p ≡ 1 (mod 840) makes up about 55% of the primes reaching Stage 1 (v9). That reflects how many sieve rules apply to each class, so it is a property of **this sieve**, not of the primes. We don't attach significance tests to it.
- **Growth of the largest z** (about 4 digits per decade of p) follows directly from the Type II construction z ≈ p·(px+…)/r with x ≈ p/4. It is a sanity check, not a finding.
- **Side experiments** from development (adversarial primes p ≡ 1 mod lcm(1..B) up to B = 223, and exact solution counts f(p) for p ≤ 120,000) were run in a sandbox and are not included as results. Much larger f(p) computations already appear in Mihnea & Dumitru (2025).
