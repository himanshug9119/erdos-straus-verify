#!/usr/bin/env python3
"""
merge_and_audit.py — Zero-gap merger & independent exact Fraction auditor
for Erdős–Straus research CSV shards (compatible with es_research v8 & es_v9).

Usage:
  python3 merge_and_audit.py results_1QT_v9.csv results_1QT_to_10QT.csv results_10QT_to_100QT.csv
"""
import csv, sys
from fractions import Fraction

def main():
    paths = sys.argv[1:] or ["results_1QT_v9.csv", "results_1QT_to_10QT.csv", "results_10QT_to_100QT.csv"]
    rows = []
    for p in paths:
        try:
            with open(p) as f:
                loaded = list(csv.DictReader(f))
                print(f"Loaded {len(loaded):>4} shards from {p}")
                rows.extend(loaded)
        except FileNotFoundError:
            print(f"Skipping missing file: {p}")

    if not rows:
        print("No rows loaded.")
        sys.exit(1)

    seen = {(int(r["lo"]), int(r["hi"])): r for r in rows}
    rows = [seen[k] for k in sorted(seen)]

    # Ranges must tile [first lo, last hi] exactly. A full verification claim also needs first lo == 2.
    lo_min = int(rows[0]["lo"])
    expected_lo, gaps = lo_min, 0
    for r in rows:
        lo, hi, span = int(r["lo"]), int(r["hi"]), int(r["span"])
        assert hi - lo + 1 == span, f"Bad span in {r['label']}: {lo}..{hi}"
        if lo != expected_lo:
            print(f"WARNING GAP/OVERLAP: expected {expected_lo:,}, got {lo:,} ({r['label']})")
            gaps += 1
        expected_lo = hi + 1

    eq_ok, fails = 0, 0
    for r in rows:
        fails += int(r["fails"])
        assert Fraction(4, int(r["maxz_p"])) == Fraction(1, int(r["maxz_x"])) + Fraction(1, int(r["maxz_y"])) + Fraction(1, int(r["maxz_z"]))
        assert Fraction(4, int(r["last_p"])) == Fraction(1, int(r["last_x"])) + Fraction(1, int(r["last_y"])) + Fraction(1, int(r["last_z"]))
        eq_ok += 2

    out_path = "results_MERGED.csv"
    with open(out_path, "w", newline="") as f:
        w = csv.DictWriter(f, fieldnames=list(rows[0].keys()))
        w.writeheader()
        w.writerows(rows)

    hi_max   = max(int(r["hi"]) for r in rows)
    tot_span = sum(int(r["span"]) for r in rows)
    tot_time = sum(float(r["time_s"]) for r in rows)
    tot_mr   = sum(int(r["mr"]) for r in rows)
    tot_p    = sum(int(r["primes"]) for r in rows)
    tot_s1t1 = sum(int(r["s1_t1"]) for r in rows)
    tot_s1t2 = sum(int(r["s1_t2"]) for r in rows)
    tot_s2t1 = sum(int(r["s2_t1"]) for r in rows)
    tot_s2t2 = sum(int(r["s2_t2"]) for r in rows)
    tot_gt   = sum(int(r["gt128"]) for r in rows)
    tot_s2   = tot_s2t1 + tot_s2t2

    best_dx = max(rows, key=lambda r: int(r["max_dx"]))
    best_z  = max(rows, key=lambda r: (int(r["max_dig"]), int(r["maxz_z"])))

    print("\n================ MASTER AUDIT REPORT ================")
    print(f"Merged CSV:           {out_path} ({len(rows)} unique shards)")
    covered = f"[{lo_min:,}, {hi_max:,}]"
    if gaps:
        print(f"Covered range:        {covered}  -- NOT contiguous ({gaps} gap/overlap), no range claim")
    else:
        note = "" if lo_min == 2 else "  (contiguous, but does not start at 2: combine with lower ranges for a full claim)"
        print(f"Verified range:       {covered}  ({tot_span:,} ints){note}")
    print(f"Gaps / overlaps:      {gaps}")
    print(f"Compute time:         {tot_time:,.2f} s ({tot_time/3600:.2f} hr)")
    print(f"Avg throughput:       {tot_span/(tot_time*1e9):,.2f} B/s ({tot_span/(tot_time*1e12):.3f} T/s)")
    print(f"Miller-Rabin calls:   {tot_mr:,}")
    print(f"Survivor primes:      {tot_p:,}  (S1 T1={tot_s1t1:,}, T2={tot_s1t2:,} | S2 T1={tot_s2t1:,}, T2={tot_s2t2:,})")
    print(f"Stage-2 rate:         {100*tot_s2/tot_p:.4f}%  |  >128-bit (u256): {tot_gt:,}")
    print(f"Fraction audits:      {eq_ok}/{eq_ok} EXACT TRUE")
    print(f"Failures:             {fails}")
    print(f"Record max_dx:        dx={best_dx['max_dx']} at p={int(best_dx['hardest_p']):,} "
          f"(mod 840={int(best_dx['hardest_p'])%840}, mod 2520={int(best_dx['hardest_p'])%2520})")
    print(f"Record max_dig(z):    {best_z['max_dig']} digits at p={int(best_z['maxz_p']):,}")
    print(f"  4/{best_z['maxz_p']} = 1/{best_z['maxz_x']} + 1/{best_z['maxz_y']} + 1/{best_z['maxz_z']}")

    print("\n--- Mordell 6-Class Breakdown (mod 840) ---")
    classes = [1, 121, 169, 289, 361, 529]
    cp = [sum(int(r[f"cp{c}"]) for r in rows) for c in classes]
    cs = [sum(int(r[f"cs{c}"]) for r in rows) for c in classes]
    for c, p, s in zip(classes, cp, cs):
        print(f"  p ≡ {c:3d}: {p:>13,} primes ({100*p/tot_p:6.3f}%) | S2={s:>10,} | S2/prime={100*s/p:.4f}%")
    print(f"  p ≡ 1 vs mean of other 5 (abs S2): {cs[0] / (sum(cs[1:])/5):.2f}x")
    print("=====================================================")

if __name__ == "__main__":
    main()
