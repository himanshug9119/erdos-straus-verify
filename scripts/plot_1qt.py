import csv, math
import matplotlib.pyplot as plt

with open("results_1QT.csv") as f:
    rows = list(csv.DictReader(f))

mid_T = [(int(r["lo"]) + int(r["hi"])) / 2e12 for r in rows]
primes = [int(r["primes"]) / 1e6 for r in rows]
s2_rate = [100 * (int(r["s2_t1"]) + int(r["s2_t2"])) / int(r["primes"]) for r in rows]
max_dig = [int(r["max_dig"]) for r in rows]
bps = [float(r["bps"]) for r in rows]

classes = [1, 121, 169, 289, 361, 529]
cp = [sum(int(r[f"cp{c}"]) for r in rows) / 1e6 for c in classes]
cs = [sum(int(r[f"cs{c}"]) for r in rows) / 1e3 for c in classes]

fig, ax = plt.subplots(2, 2, figsize=(12, 8), dpi=140)
fig.suptitle("Erdős–Straus Exhaustive Verification: [2, 10¹⁵] (89.66M Primes, 0 Failures)", fontweight="bold")

ax[0,0].plot(mid_T, primes, "o-", markersize=3)
ax[0,0].set(xlabel="Range midpoint (Trillions)", ylabel="Survivor primes / 25T (M)", title="A. Prime Density Decay (Matches 1/ln n)")
ax[0,0].grid(alpha=0.25)

ax[0,1].plot(mid_T, s2_rate, "s-", markersize=3, color="#d62728", label="Stage-2 rate (%)")
ax[0,1].set(xlabel="Range midpoint (Trillions)", ylabel="Stage-2 / Survivor (%)", title="B. Stage-2 Rate & Max Digits(z)")
ax[0,1].grid(alpha=0.25)
ax2 = ax[0,1].twinx()
ax2.plot(mid_T, max_dig, "^--", markersize=3, color="#1f77b4", label="Max digits(z)")
ax2.set_ylabel("Max digits(z)", color="#1f77b4")

ax[1,0].bar([f"≡{c}" for c in classes], cs, color=["#d62728"] + ["#2ca02c"]*5, edgecolor="k")
ax[1,0].set(xlabel="Mordell Class (mod 840)", ylabel="Stage-2 Hard Primes (thousands)", title="C. Absolute Stage-2 Hardness (p ≡ 1 Dominates 4.15×)")
ax[1,0].grid(axis="y", alpha=0.25)

ax[1,1].plot(mid_T, bps, "o-", markersize=3, color="#9467bd")
ax[1,1].set(xlabel="Range midpoint (Trillions)", ylabel="Throughput (Billion ints/s)", title="D. Sustained 20-Thread Throughput")
ax[1,1].grid(alpha=0.25)

plt.tight_layout(rect=[0, 0, 1, 0.94])
plt.savefig("erdos_straus_1QT.png", dpi=140)
print("Saved erdos_straus_1QT.png")