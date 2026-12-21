# Method: how `es_v9` checks the conjecture

Everything here describes `src/es_v9.cpp` as it is. Line-level details are in the source.

## 1. Reductions (standard)

1. **Primes suffice.** If 4/p = 1/x + 1/y + 1/z, then 4/(kp) = 1/(kx) + 1/(ky) + 1/(kz). So checking every prime p ≤ N checks every n ≤ N.
2. **Mordell's classes.** Classical polynomial identities solve every prime except possibly those with
   p mod 840 ∈ {1, 121, 169, 289, 361, 529} (all quadratic residues).
3. **Lift to mod 2520.** v9 splits those 6 classes into 18 classes mod 2520 = lcm(1..10):
   `{1, 121, 169, 289, 361, 529, 841, 961, 1009, 1129, 1201, 1369, 1681, 1801, 1849, 1969, 2041, 2209}`.
   This is the same set of integers, just indexed more finely, so congruence rules mod 9 can be applied (see §3).

Only n in these 18 classes are ever examined. For every other prime, the reduction above is the proof.

## 2. The two identity families

With x > p/4 and r = 4x − p, we have 4/p − 1/x = r/(px). Every solution has one of two shapes:

- **Type I** (p | y and p | z): pick a divisor u of x², set v = x²/u. If r | (x + u) and r | (x + v), then
  y = p(x+u)/r and z = p(x+v)/r.
- **Type II** (p | z only): if r | (px + u) and r | (pv + x), then
  y = (px+u)/r and z = p(pv+x)/r.

Fixing small parameters turns these into **congruence rules**: if p falls in a certain residue class mod M, a solution exists in closed form.

- **Type I rule** (a, b, c with c | a+b and r = (a+b)/c): if n ≡ −r (mod 4ab), then
  x = ab·d, y = ac·d·n, z = bc·d·n with d = (n+r)/(4ab).
- **Type II rule** (a, b, c with a | b+c, k = (b+c)/a, gcd(k, 4bc) = 1): if n ≡ −k⁻¹ (mod 4bc), the solution is built from d = (kn+1)/(4bc).

These identities hold for any n in the class, prime or not, which is what makes the inverted sieve below possible.

## 3. Pipeline

```
for each of 18 classes c (mod 2520), for each block of 262,144 candidates n = 2520k + c:
  ┌ bitmap stage ───────────────────────────────────────────────────────┐
  │ W23 wheel   : precomputed kills for q = 11,13,17,19,23 (period      │
  │               1,062,347 per class), copied in with a bit shift      │
  │ L1 sieve    : q in (23, Q_SIEVE]: mark killed residues in a 32 KB   │
  │               bitmap                                                │
  └─────────────────────────────────────────────────────────────────────┘
  for each unmarked bit:
    post-filter : q in (Q_SIEVE, Q_FILT], sorted by kill density;
                  n mod q via multiply-high (floor(2^64/q)) + one correction
    Miller–Rabin: survivors only; composites are dropped (their prime
                  factors are checked elsewhere in the range)
    Stage 1     : 9,416 Type I/II rules (small parameters), first match wins
    Stage 2     : direct search: x = floor(p/4)+1+dx for dx = 0..49,999;
                  factor x (trial division + Pollard–Brent), enumerate
                  divisors u of x², test Type I and Type II
```

### Which residues count as "killed"

For each sieve prime q and each multiple-of-4 divisor d of 2520 (24 values), the code enumerates Type I and Type II rules with modulus **M = d·q**. Since gcd(q, 2520) = 1, by CRT a rule n ≡ R (mod dq) applies to the whole residue class (n mod 2520 = c, n mod q = R mod q) whenever c ≡ R (mod d). Those residues are marked dead for that class. Residue 0 mod q is also dead: such n is composite, and its factor q is a small prime checked elsewhere.

Using divisors of 2520 rather than 840 is what the mod-2520 lift buys: divisors such as 36, 72, 180, 252, 360, 504, 1260 and 2520 contain 9, so more rules apply per class. On [2, 10¹²] with the same flags (41/500), the primes reaching Stage 1 drop from 109,937 (v8) to 43,332 (v9).

### Phase A (small n)

A rule only gives positive x, y, z once n is larger than its modulus. Any n below `2520 · (max(Q_SIEVE, Q_FILT) + 2)` (1,139,040 with the 37/450 build) is therefore solved directly through Stage 1 and Stage 2, never by the sieve.

### Startup self-checks

- Every sieve rule is checked on one instance (n = R + 10M) with exact 128-bit arithmetic. The binary prints the count as `proven_d2520_rules` (4,496 at 37/450, 4,996 at 41/500, 3,974 at 31/400). These are linear parametric identities, so one exact instance catches coding errors in the formula. It is a spot check, not a formal proof.
- Every Stage-1 rule is expanded and checked on one instance.
- The multiply-high filter is compared with `%` at lo, hi−1 and hi.

## 4. Exactness

- **No floating point** anywhere in the decision path.
- **Primality:** deterministic Miller–Rabin with bases {2, 3, 5, 7, 11, 13, 17} for n < 341,550,071,728,321, and the first 12 primes above that (deterministic for all 64-bit n).
- **Big numbers:** z can exceed 128 bits (69–70 digits near 10¹⁸), so a small unsigned 256-bit type (`u256`, 77 decimal digits) is used, with overflow checks in Stage 2.
- **Failure is loud.** If no solution is found (search budget exhausted, or a Stage-2 `u256` overflow every time), the prime is printed as `FAIL p=…` and counted. Overflow cannot turn into a silent pass.

## 5. Tunables

| Flag | Meaning | Used in runs |
|---|---|---|
| `Q_SIEVE` | largest q marked in the L1 bitmap | 41 (v8), 31 (v9 1QT), 37 (v9 10QT and later) |
| `Q_FILT` | largest q in the post-filter | 500, 400, 450 respectively |

Different flags change the speed and the survivor counts, but not correctness. Both v9 settings used in production (31/400 and 37/450) pass the audit.

## 6. Comparison with published methods (only what the papers state)

- **Salez (2014)** introduced *modular filters*, sets of residues mod m for which the conjecture is known, combined them via CRT, and checked up to 10¹⁷ with a C++ program.
- **Mihnea & Dumitru (2025)** extended Salez's approach with the modulus S₂₉ and 140,000 prime filters, with a Python rewrite for filter generation and C++/GMP for the checks, reaching 10¹⁸ in about two weeks.
- **This engine** generates its filters directly from Type I/II parametric congruences of modulus d·q (d | 2520). It applies them in an inverted bitmap sieve, so most candidates are rejected before any primality test, and it uses fixed-width 64/128/256-bit arithmetic instead of GMP in the hot path.

We have not compared source code with either paper, so we make no claim about which approach is faster on equal hardware.

## Limits

Notes from reading the code, for anyone extending past 10¹⁸:

- Candidates are 64-bit. Expressions such as `4*x − p`, the candidate index `base + k·2520 + c`, and `p + rk` need review as n approaches 2⁶⁴ ≈ 1.8 × 10¹⁹.
- The largest z observed grows by about 4 digits per decade of p (57 digits up to 10¹⁵, 61 up to 10¹⁶, 65 up to 10¹⁷, 70 in a 1.5 × 10¹⁸ window). That projects to the mid-70s near 10¹⁹, close to the 77-digit `u256` limit. Stage-2 overflows fail loudly (see §4) rather than passing.
- Stage 2 gives up after dx = 50,000. The largest dx seen up to 10¹⁷ is 33.
