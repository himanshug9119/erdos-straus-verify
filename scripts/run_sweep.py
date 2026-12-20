#!/usr/bin/env python3
import csv, os, subprocess, sys, time
from fractions import Fraction

COLS = [
    "label","lo","hi","span","time_s","bps","threads","small_ok",
    "mr","primes","s1_t1","s1_t2","s2_t1","s2_t2","gt128","max_dig",
    "max_dx","hardest_p","maxz_p","maxz_x","maxz_y","maxz_z",
    "last_p","last_x","last_y","last_z",
    "cp1","cp121","cp169","cp289","cp361","cp529",
    "cs1","cs121","cs169","cs289","cs361","cs529","fails"
]

def main():
    if len(sys.argv) < 4:
        print("Usage: python3 run_sweep.py <total_limit> <shard_size> <threads> [csv_file]")
        print("Example (100T): python3 run_sweep.py 100000000000000 5000000000000 20 results.csv")
        print("Example (1QT):  python3 run_sweep.py 1000000000000000 10000000000000 20 results_1qt.csv")
        sys.exit(1)

    limit = int(sys.argv[1])
    shard = int(sys.argv[2])
    threads = int(sys.argv[3])
    out_csv = sys.argv[4] if len(sys.argv) >= 5 else "results.csv"

    done = set()
    if os.path.exists(out_csv) and os.path.getsize(out_csv) > 0:
        with open(out_csv) as f:
            for r in csv.DictReader(f):
                done.add((int(r["lo"]), int(r["hi"])))
    else:
        with open(out_csv, "w", newline="") as f:
            csv.writer(f).writerow(COLS)

    shards = []
    lo = 2
    idx = 0
    while lo <= limit:
        hi = min(limit, (idx + 1) * shard)
        shards.append((f"s{idx:04d}", lo, hi))
        lo = hi + 1
        idx += 1

    todo = [s for s in shards if (s[1], s[2]) not in done]
    print(f"Total shards: {len(shards)} | Already done: {len(done)} | Remaining: {len(todo)}", flush=True)

    t0 = time.time()
    ints_done = 0
    for i, (lbl, lo, hi) in enumerate(todo, 1):
        res = subprocess.run(
            ["nice", "-n", "10", "./es_research", str(lo), str(hi), lbl, str(threads), "--csv"],
            capture_output=True, text=True
        )
        if res.returncode != 0:
            print(f"FAIL on {lbl} [{lo},{hi}]: {res.stderr}", flush=True)
            sys.exit(res.returncode)

        vals = next(csv.reader([res.stdout.strip()]))
        if len(vals) != len(COLS):
            print(f"Bad CSV field count on {lbl}: {len(vals)}", flush=True)
            sys.exit(2)
        d = dict(zip(COLS, vals))
        assert int(d["fails"]) == 0, f"COUNTEREXAMPLE OR BOUND HIT IN {lbl}!"
        assert Fraction(4, int(d["maxz_p"])) == Fraction(1, int(d["maxz_x"])) + Fraction(1, int(d["maxz_y"])) + Fraction(1, int(d["maxz_z"]))
        assert Fraction(4, int(d["last_p"])) == Fraction(1, int(d["last_x"])) + Fraction(1, int(d["last_y"])) + Fraction(1, int(d["last_z"]))

        with open(out_csv, "a", newline="") as f:
            csv.writer(f).writerow(vals)
            f.flush()

        ints_done += (hi - lo + 1)
        elapsed = time.time() - t0
        avg_bps = ints_done / (elapsed * 1e9)
        rem_ints = sum(h - l + 1 for _, l, h in todo[i:])
        eta_min = (rem_ints / (avg_bps * 1e9)) / 60.0 if avg_bps > 0 else 0
        print(f"[{i}/{len(todo)}] {lbl} [{lo:,}..{hi:,}] | {d['time_s']}s | {d['bps']} B/s | "
              f"primes={d['primes']} S2={int(d['s2_t1'])+int(d['s2_t2'])} max_dig={d['max_dig']} "
              f"max_dx={d['max_dx']} | audit=OK | ETA={eta_min:.1f}m", flush=True)

    print("ALL SHARDS COMPLETE & AUDITED WITH 0 FAILURES!", flush=True)

if __name__ == "__main__":
    main()