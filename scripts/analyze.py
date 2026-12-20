#!/usr/bin/env python3
import csv, sys
from fractions import Fraction

path = sys.argv[1] if len(sys.argv) >= 2 else "results_100T.csv"
classes = [1, 121, 169, 289, 361, 529]

with open(path) as f:
    rows = list(csv.DictReader(f))

tot_span = sum(int(r["span"]) for r in rows)
tot_time = sum(float(r["time_s"]) for r in rows)
tot_mr   = sum(int(r["mr"]) for r in rows)
tot_p    = sum(int(r["primes"]) for r in rows)
tot_s1t1 = sum(int(r["s1_t1"]) for r in rows)
tot_s1t2 = sum(int(r["s1_t2"]) for r in rows)
tot_s2t1 = sum(int(r["s2_t1"]) for r in rows)
tot_s2t2 = sum(int(r["s2_t2"]) for r in rows)
tot_gt   = sum(int(r["gt128"]) for r in rows)
tot_fail = sum(int(r["fails"]) for r in rows)

best_dx = max(rows, key=lambda r: int(r["max_dx"]))
best_z  = max(rows, key=lambda r: int(r["max_dig"]))
last_r  = max(rows, key=lambda r: int(r["hi"]))

# Re-audit record equations independently
assert Fraction(4, int(best_z["maxz_p"])) == Fraction(1, int(best_z["maxz_x"])) + Fraction(1, int(best_z["maxz_y"])) + Fraction(1, int(best_z["maxz_z"]))
assert Fraction(4, int(last_r["last_p"])) == Fraction(1, int(last_r["last_x"])) + Fraction(1, int(last_r["last_y"])) + Fraction(1, int(last_r["last_z"]))

print(f"=== SUMMARY: {path} ({len(rows)} shards) ===")
print(f"Range checked:      [2, {int(last_r['hi']):,}]  ({tot_span:,} ints)")
print(f"Compute time:       {tot_time:.2f} s ({tot_time/60:.2f} min)  |  Avg speed: {tot_span/(tot_time*1e9):.2f} B/s")
print(f"Miller-Rabin calls: {tot_mr:,}")
print(f"Survivor primes:    {tot_p:,}  (S1 T1={tot_s1t1:,}, T2={tot_s1t2:,} | S2 T1={tot_s2t1:,}, T2={tot_s2t2:,})")
print(f"Stage-2 rate:       {100*(tot_s2t1+tot_s2t2)/tot_p:.4f}%  |  >128-bit (u256): {tot_gt:,}")
print(f"Failures:           {tot_fail}")
print(f"Record max_dx:      dx={best_dx['max_dx']} at p={int(best_dx['hardest_p']):,} (mod 840 = {int(best_dx['hardest_p'])%840})")
print(f"Record max_dig(z):  {best_z['max_dig']} digits at p={int(best_z['maxz_p']):,}")
print(f"  4/{best_z['maxz_p']} = 1/{best_z['maxz_x']} + 1/{best_z['maxz_y']} + 1/{best_z['maxz_z']}")

print("\n--- Mordell 6-Class Breakdown (mod 840) ---")
cp = [sum(int(r[f"cp{c}"]) for r in rows) for c in classes]
cs = [sum(int(r[f"cs{c}"]) for r in rows) for c in classes]
for c, p, s in zip(classes, cp, cs):
    print(f"  p ≡ {c:3d}: {p:>10,} primes ({100*p/tot_p:6.3f}%) | S2={s:>7,} | S2/prime={100*s/p:.4f}%")
print("Re-audit of record equations: PASSED (exact Fraction)")