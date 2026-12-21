// ============================================================================
//  ERDŐS–STRAUS CONJECTURE (1948, OPEN):  4/n = 1/x + 1/y + 1/z
//  Research Engine v9 — C++17, Full mod-2520 (18-Class) Salez–Elsholtz–Tao
//
//  Compile:
//    g++ -std=c++17 -O3 -march=native -Wall -Wextra -Wpedantic -pthread -DQ_SIEVE=31 -DQ_FILT=400 es_v9.cpp -o es_v9
//  Usage:
//    ./es_v9 <lo> <hi> [label] [threads] [--csv]
// ============================================================================

#include <algorithm>
#include <array>
#include <atomic>
#include <chrono>
#include <cstdint>
#include <cstring>
#include <iomanip>
#include <iostream>
#include <mutex>
#include <numeric>
#include <string>
#include <string_view>
#include <thread>
#include <unordered_set>
#include <vector>

using u8   = std::uint8_t;
using u16  = std::uint16_t;
using u32  = std::uint32_t;
using u64  = std::uint64_t;
__extension__ using u128 = unsigned __int128;

#ifndef Q_SIEVE
#define Q_SIEVE 31
#endif
#ifndef Q_FILT
#define Q_FILT 400
#endif

static constexpr u64 kBaseMod   = 2520ULL;
static constexpr u32 kQSieve    = Q_SIEVE;
static constexpr u32 kQFilt     = Q_FILT;
static constexpr u64 kSafeStart = kBaseMod * ((kQSieve > kQFilt ? kQSieve : kQFilt) + 2ULL);
static constexpr std::array<u32, 6> kMordell6 = {1, 121, 169, 289, 361, 529};
static constexpr std::size_t kNumCls = 18;
static constexpr std::array<u32, kNumCls> kHard18 = {
    1,    121,  169,  289,  361,  529,
    841,  961,  1009, 1129, 1201, 1369,
    1681, 1801, 1849, 1969, 2041, 2209
};
static constexpr u64 kWheelLen = 11ULL * 13ULL * 17ULL * 19ULL * 23ULL;

static inline int ctz64(u64 x) noexcept { return __builtin_ctzll(x); }
static inline int ctz32(u32 x) noexcept { return __builtin_ctz(x); }
static inline int popcnt64(u64 x) noexcept { return __builtin_popcountll(x); }

struct u256 {
    u128 hi = 0, lo = 0;
    constexpr u256() noexcept = default;
    constexpr u256(u128 l) noexcept : hi(0), lo(l) {}
    constexpr u256(u128 h, u128 l) noexcept : hi(h), lo(l) {}
    constexpr bool is_zero() const noexcept { return hi == 0 && lo == 0; }
    constexpr bool operator>(const u256& o) const noexcept { return hi != o.hi ? hi > o.hi : lo > o.lo; }

    static constexpr u256 mul128(u128 a, u128 b) noexcept {
        u64 a0 = static_cast<u64>(a), a1 = static_cast<u64>(a >> 64);
        u64 b0 = static_cast<u64>(b), b1 = static_cast<u64>(b >> 64);
        u128 p00 = u128(a0) * b0, p01 = u128(a0) * b1;
        u128 p10 = u128(a1) * b0, p11 = u128(a1) * b1;
        u128 mid = (p00 >> 64) + u64(p01) + u64(p10);
        return {p11 + (p01 >> 64) + (p10 >> 64) + (mid >> 64), (mid << 64) | u64(p00)};
    }
    static constexpr u256 add128(u128 a, u128 b) noexcept {
        u128 l = a + b;
        return {l < a ? u128(1) : u128(0), l};
    }
    constexpr u256 div_u64(u64 d, u64& rem_out) const noexcept {
        u128 q_hi = hi / d, r_hi = hi % d;
        u128 mid = (r_hi << 64) | u64(lo >> 64);
        u128 q_m = mid / d, r_m = mid % d;
        u128 low = (r_m << 64) | u64(lo);
        u128 q_l = low / d;
        rem_out = static_cast<u64>(low % d);
        return {q_hi, (q_m << 64) | q_l};
    }
    constexpr u256 mul_u64(u64 m, bool& overflow) const noexcept {
        if (m != 0 && hi > (~u128(0) / m)) { overflow = true; return {0, 0}; }
        u256 p_lo = mul128(lo, m);
        u128 h1 = hi * m;
        if (h1 > ~u128(0) - p_lo.hi) { overflow = true; return {0, 0}; }
        return {h1 + p_lo.hi, p_lo.lo};
    }
};

static std::string to_str256(u256 v) {
    if (v.is_zero()) return "0";
    std::string s;
    while (!v.is_zero()) {
        u64 rem = 0;
        v = v.div_u64(10, rem);
        s.push_back(static_cast<char>('0' + rem));
    }
    std::reverse(s.begin(), s.end());
    return s;
}

static inline int digits10_256(u256 v) noexcept {
    if (v.is_zero()) return 1;
    int d = 0;
    while (!v.is_zero()) { u64 rem = 0; v = v.div_u64(10, rem); ++d; }
    return d;
}

constexpr u128 gcd128(u128 a, u128 b) noexcept {
    while (b != 0) { u128 t = a % b; a = b; b = t; }
    return a;
}

constexpr u64 mod_pow(u64 base, u64 exp, u64 mod) noexcept {
    u64 res = 1;
    base %= mod;
    while (exp > 0) {
        if (exp & 1) res = static_cast<u64>((u128(res) * base) % mod);
        base = static_cast<u64>((u128(base) * base) % mod);
        exp >>= 1;
    }
    return res;
}

constexpr u64 mod_inv_u64(u64 a, u64 m) noexcept {
    std::int64_t t = 0, nt = 1;
    std::int64_t r = static_cast<std::int64_t>(m), nr = static_cast<std::int64_t>(a % m);
    while (nr != 0) {
        std::int64_t q = r / nr;
        std::int64_t tmp = t - q * nt; t = nt; nt = tmp;
        tmp = r - q * nr; r = nr; nr = tmp;
    }
    if (t < 0) t += static_cast<std::int64_t>(m);
    return static_cast<u64>(t);
}

constexpr u64 inv_mod_2_64(u64 m) noexcept {
    u64 inv = m;
    for (int i = 0; i < 5; ++i) inv *= 2 - m * inv;
    return inv;
}

constexpr bool is_prime_u64(u64 n) noexcept {
    if (n < 2) return false;
    for (u64 p : {2ULL, 3ULL, 5ULL, 7ULL, 11ULL, 13ULL, 17ULL, 19ULL, 23ULL, 29ULL, 31ULL, 37ULL}) {
        if (n == p) return true;
        if (n % p == 0) return false;
    }
    u64 d = n - 1;
    int s = 0;
    while ((d & 1) == 0) { d >>= 1; ++s; }
    constexpr u64 kBasesSmall[] = {2, 3, 5, 7, 11, 13, 17};
    constexpr u64 kBasesFull[]  = {2, 3, 5, 7, 11, 13, 17, 19, 23, 29, 31, 37};
    const u64* bases = (n < 341550071728321ULL) ? kBasesSmall : kBasesFull;
    int nb = (n < 341550071728321ULL) ? 7 : 12;
    for (int i = 0; i < nb; ++i) {
        u64 a = bases[i];
        if (a >= n) break;
        u64 x = mod_pow(a, d, n);
        if (x == 1 || x == n - 1) continue;
        bool comp = true;
        for (int r = 1; r < s; ++r) {
            x = static_cast<u64>((u128(x) * x) % n);
            if (x == n - 1) { comp = false; break; }
        }
        if (comp) return false;
    }
    return true;
}

constexpr bool verify_exact_128(u64 p, u64 x, u128 y, u128 z) noexcept {
    if (x == 0 || y == 0 || z == 0 || u128(4) * x <= p) return false;
    u64 n1 = static_cast<u64>(u128(4) * x - p);
    u128 d1 = u128(p) * x;
    u64 g1 = std::gcd(n1, static_cast<u64>(d1 % n1));
    n1 /= g1; d1 /= g1;
    u128 g = gcd128(y, z);
    u128 ys = y / g, zs = z / g;
    u128 s = ys + zs;
    u128 g2 = gcd128(g, s);
    s /= g2;
    u128 gs = g / g2;
    if (s != n1 || gs > d1 || d1 % gs != 0) return false;
    u128 rem = d1 / gs;
    if (ys > rem || rem % ys != 0) return false;
    return (rem / ys) == zs;
}

constexpr bool verify_parametric_exact(u64 p, u64 x, u64 r, u128 u, u128 v, u8 type) noexcept {
    if (u128(4) * x <= p || u128(4) * x - p != r || r == 0) return false;
    u256 prod = u256::mul128(u, v);
    u256 x2   = u256::mul128(x, x);
    if (prod.hi != x2.hi || prod.lo != x2.lo) return false;
    if (type == 1) return ((u128(x) + u) % r == 0) && ((u128(x) + v) % r == 0);
    u256 px = u256::mul128(p, x);
    u128 plo = px.lo + u;
    u256 pxu{px.hi + (plo < px.lo ? 1 : 0), plo};
    u256 pv = u256::mul128(p, v);
    u128 vlo = pv.lo + x;
    u256 xpv{pv.hi + (vlo < pv.lo ? 1 : 0), vlo};
    u64 r1 = 0, r2 = 0;
    (void)pxu.div_u64(r, r1);
    (void)xpv.div_u64(r, r2);
    return (r1 == 0) && (r2 == 0);
}

static_assert(verify_exact_128(2, 1, 2, 2));
static_assert(verify_exact_128(3, 1, 4, 12));
static_assert(verify_exact_128(5, 2, 4, 20));
static_assert(verify_exact_128(7, 2, 15, 210));
static_assert(verify_exact_128(1009, 253, 88792, 2042216));
static_assert(is_prime_u64(1000000000000000003ULL));

static u64 pollard_brent(u64 n) noexcept {
    if ((n & 1) == 0) return 2;
    for (u64 c = 1; ; ++c) {
        u64 y = 2, r = 1, q = 1, g = 1, x = 2, ys = 2;
        auto f = [&](u64 v) noexcept { return static_cast<u64>((u128(v) * v + c) % n); };
        constexpr u64 m = 64;
        while (g == 1) {
            x = y;
            for (u64 i = 0; i < r; ++i) y = f(y);
            u64 k = 0;
            while (k < r && g == 1) {
                ys = y;
                u64 lim = std::min(m, r - k);
                for (u64 i = 0; i < lim; ++i) {
                    y = f(y);
                    u64 diff = x > y ? x - y : y - x;
                    q = static_cast<u64>((u128(q) * diff) % n);
                }
                g = std::gcd(q, n);
                k += m;
            }
            r <<= 1;
        }
        if (g == n) {
            do {
                ys = f(ys);
                u64 diff = x > ys ? x - ys : ys - x;
                g = std::gcd(diff, n);
            } while (g == 1);
        }
        if (g != n) return g;
    }
}

struct PrimePow { u64 p; u8 e; };

static void factor_rec(u64 n, std::vector<u64>& pf) noexcept {
    if (n <= 1) return;
    if (is_prime_u64(n)) { pf.push_back(n); return; }
    u64 d = pollard_brent(n);
    factor_rec(d, pf);
    factor_rec(n / d, pf);
}

static void factor_u64(u64 n, std::vector<PrimePow>& out) noexcept {
    out.clear();
    static constexpr u32 kSmall[] = {2,3,5,7,11,13,17,19,23,29,31,37,41,43,47,53,59,61,67,71,73,79,83,89,97};
    for (u32 pr : kSmall) {
        if (u64(pr) * pr > n) break;
        if (n % pr == 0) {
            u8 e = 0;
            do { n /= pr; ++e; } while (n % pr == 0);
            out.push_back({pr, e});
        }
    }
    if (n > 1) {
        std::vector<u64> pf;
        factor_rec(n, pf);
        std::sort(pf.begin(), pf.end());
        for (std::size_t i = 0; i < pf.size(); ) {
            u64 pr = pf[i]; u8 e = 0;
            while (i < pf.size() && pf[i] == pr) { ++i; ++e; }
            out.push_back({pr, e});
        }
    }
}

struct ClassPrimeRules { u32 q, inv2520, mod_r; std::vector<u32> killed; };

struct PostFilterPrime {
    u32 q;
    u64 magic;
    std::array<u64, 16> mask;
    bool is_dead(u64 n) const noexcept {
        u64 quot = static_cast<u64>((u128(n) * magic) >> 64);
        u64 rem = n - quot * q;
        if (rem >= q) rem -= q;
        return (mask[rem >> 6] >> (rem & 63)) & 1ULL;
    }
};

static std::vector<u32> sieve_small_primes(u32 lim) {
    std::vector<bool> comp(lim + 1, false);
    std::vector<u32> ps;
    for (u32 i = 3; i * i <= lim; i += 2)
        if (!comp[i])
            for (u32 j = i * i; j <= lim; j += 2 * i) comp[j] = true;
    for (u32 i = 11; i <= lim; i += 2)
        if (!comp[i]) ps.push_back(i);
    return ps;
}

static std::array<std::vector<u8>, kNumCls> compute_killed_d2520(u32 q, u64& out_proven_rules) {
    static constexpr u32 kDivs2520[] = {
        4, 8, 12, 20, 24, 28, 36, 40, 56, 60, 72, 84,
        120, 140, 168, 180, 252, 280, 360, 420, 504, 840, 1260, 2520
    };
    std::array<std::vector<u8>, kNumCls> dead;
    for (auto& v : dead) { v.assign(q, 0); v[0] = 1; }
#ifdef INJECT_BUG
    if (q == 29) for (auto& v : dead) v[1] = 1;  // deliberately wrong kill, for mutation testing
#endif
    for (u32 d : kDivs2520) {
        u32 M = d * q, ab = M / 4;
        for (u32 a = 1; a * a <= ab; ++a) {
            if (ab % a != 0) continue;
            u32 b = ab / a, s = a + b;
            for (u32 t = 1; t * t <= s; ++t) {
                if (s % t != 0) continue;
                u32 pair[2] = {t, s / t};
                int cnt = (t * t == s) ? 1 : 2;
                for (int idx = 0; idx < cnt; ++idx) {
                    u32 val = pair[idx];
                    {
                        u32 c = val, r = s / c;
                        u32 rem = (M - (r % M)) % M;
                        u32 rem_d = rem % d, rem_q = rem % q;
                        bool used = false;
                        for (std::size_t ci = 0; ci < kNumCls; ++ci)
                            if (kHard18[ci] % d == rem_d) { dead[ci][rem_q] = 1; used = true; }
                        if (used) {
                            u64 tp = rem + u64(10) * M, dd = (tp + r) / M;
                            if (!verify_exact_128(tp, u64(a) * b * dd, u128(a) * c * dd * tp, u128(b) * c * dd * tp))
                                { std::cerr << "SALEZ2520 T1 BUG\n"; std::exit(1); }
                            ++out_proven_rules;
                        }
                    }
                    {
                        u32 a2 = val, k = s / a2;
                        if (std::gcd(k, M) == 1) {
                            u32 inv_k = static_cast<u32>(mod_inv_u64(k, M));
                            u32 rem = (M - inv_k) % M;
                            u32 rem_d = rem % d, rem_q = rem % q;
                            bool used = false;
                            for (std::size_t ci = 0; ci < kNumCls; ++ci)
                                if (kHard18[ci] % d == rem_d) { dead[ci][rem_q] = 1; used = true; }
                            if (used) {
                                u64 tp = rem + u64(10) * M;
                                u64 dd = static_cast<u64>((u128(k) * tp + 1) / M);
                                if (!verify_exact_128(tp, u64(a2) * a * dd, u128(a2) * b * dd, u128(a) * b * dd * tp))
                                    { std::cerr << "SALEZ2520 T2 BUG\n"; std::exit(1); }
                                ++out_proven_rules;
                            }
                        }
                    }
                }
            }
        }
    }
    return dead;
}

struct ETRule {
    u32 M, rem, mask_pow2, rk, min_p;
    u64 inv_odd, max_q;
    u16 a, b, c;
    u8 tz, type;
    double score;
    inline bool matches(u64 p) const noexcept {
        if (p < min_p) return false;
        u64 diff = p - rem;
        if (diff & mask_pow2) return false;
        return ((diff >> tz) * inv_odd) <= max_q;
    }
};

static ETRule make_et_rule(u32 M, u32 rem, u8 type, u16 a, u16 b, u16 c, u32 rk, u32 min_p) {
    u8 tz = static_cast<u8>(ctz32(M));
    u64 m_odd = M >> tz;
    u32 g = std::gcd(M, 840u);
    int hits = 0;
    for (u32 hc : kMordell6) if (hc % g == rem % g) ++hits;
    return {M, rem, (1u << tz) - 1u, rk, min_p, inv_mod_2_64(m_odd), ~u64(0) / m_odd, a, b, c, tz, type,
            hits > 0 ? double(hits) / double(M) : 0.0};
}

static std::vector<ETRule> build_et_rules() {
    std::vector<ETRule> rules;
    std::unordered_set<u64> seen;
    for (int a = 1; a <= 90; ++a) {
        for (int b = a; a * b <= 4500; ++b) {
            if (std::gcd(a, b) != 1) continue;
            int s = a + b; u32 M = static_cast<u32>(4 * a * b);
            for (int c = 1; c * c <= s; ++c) {
                if (s % c != 0) continue;
                int cp[2] = {c, s / c};
                for (int i = 0; i < (c * c == s ? 1 : 2); ++i) {
                    int cc = cp[i], r = s / cc;
                    if ((r & 3) != 3) continue;
                    u32 rem = static_cast<u32>((M - (u32(r) % M)) % M);
                    u64 key = (u64(M) << 32) | rem;
                    if (seen.find(key) != seen.end()) continue;
                    ETRule rule = make_et_rule(M, rem, 1, u16(a), u16(b), u16(cc), u32(r), M > u32(r) ? M - u32(r) : 1);
                    if (rule.score > 0.0) { seen.insert(key); rules.push_back(rule); }
                }
            }
        }
    }
    for (int b = 1; b <= 60; ++b) {
        for (int c = b; b * c <= 1800; ++c) {
            if (std::gcd(b, c) != 1) continue;
            int s = b + c; u32 M = static_cast<u32>(4 * b * c);
            for (int aa = 1; aa * aa <= s; ++aa) {
                if (s % aa != 0) continue;
                int ap[2] = {aa, s / aa};
                for (int i = 0; i < (aa * aa == s ? 1 : 2); ++i) {
                    int a = ap[i], k = s / a;
                    if ((k & 3) != 3 || std::gcd(u32(k), M) != 1) continue;
                    u32 inv_k = static_cast<u32>(mod_inv_u64(k, M));
                    u32 rem = (M - inv_k) % M;
                    u64 key = (u64(M) << 32) | rem;
                    if (seen.find(key) != seen.end()) continue;
                    ETRule rule = make_et_rule(M, rem, 2, u16(a), u16(b), u16(c), u32(k), (M + u32(k) - 2) / u32(k));
                    if (rule.score > 0.0) { seen.insert(key); rules.push_back(rule); }
                }
            }
        }
    }
    std::sort(rules.begin(), rules.end(), [](const ETRule& x, const ETRule& y) { return x.score > y.score; });
    return rules;
}

static inline void expand_rule(const ETRule& rule, u64 p, u64& x, u256& y, u256& z) noexcept {
    if (rule.type == 1) {
        u64 d = (p + rule.rk) / rule.M;
        x = u64(rule.a) * rule.b * d;
        y = u256::mul128(u128(rule.a) * rule.c * d, p);
        z = u256::mul128(u128(rule.b) * rule.c * d, p);
    } else {
        u64 d = static_cast<u64>((u128(rule.rk) * p + 1) / rule.M);
        x = u64(rule.a) * rule.b * d;
        y = u256(u128(rule.a) * rule.c * d);
        z = u256::mul128(u128(rule.b) * rule.c * d, p);
    }
    if (y > z) std::swap(y, z);
}

struct Solution { u64 p, x; u256 y, z; u32 dx; u8 type; u128 u, v; };

static bool search_divs_exact(const PrimePow* factors, int nfac, int idx, u128 u,
                              u64 x, u128 x2, u64 p, u64 r, Solution& out) noexcept {
    if (idx == nfac) {
        u128 v = x2 / u;
        u64 rem1 = 0, rem2 = 0;
        u256 q1 = u256::add128(x, u).div_u64(r, rem1);
        if (rem1 == 0) {
            u256 q2 = u256::add128(x, v).div_u64(r, rem2);
            if (rem2 == 0) {
                bool ov1 = false, ov2 = false;
                u256 y = q1.mul_u64(p, ov1), z = q2.mul_u64(p, ov2);
                if (!ov1 && !ov2) {
                    if (y > z) std::swap(y, z);
                    out = {p, x, y, z, static_cast<u32>(x - (p / 4 + 1)), 1, u, v};
                    return true;
                }
            }
        }
        u256 px = u256::mul128(p, x);
        u128 plo = px.lo + u;
        u256 qy = u256{px.hi + (plo < px.lo ? 1 : 0), plo}.div_u64(r, rem1);
        if (rem1 == 0) {
            u256 pv = u256::mul128(p, v);
            u128 vlo = pv.lo + x;
            u256 qz = u256{pv.hi + (vlo < pv.lo ? 1 : 0), vlo}.div_u64(r, rem2);
            if (rem2 == 0) {
                bool ov = false;
                u256 y = qy, z = qz.mul_u64(p, ov);
                if (!ov) {
                    if (y > z) std::swap(y, z);
                    out = {p, x, y, z, static_cast<u32>(x - (p / 4 + 1)), 2, u, v};
                    return true;
                }
            }
        }
        return false;
    }
    u64 pr = factors[idx].p;
    int max_e = 2 * factors[idx].e;
    u128 cur = u;
    for (int e = 0; e <= max_e; ++e) {
        if (search_divs_exact(factors, nfac, idx + 1, cur, x, x2, p, r, out)) return true;
        if (e < max_e) cur *= pr;
    }
    return false;
}

static bool solve_survivor_exact(u64 p, std::vector<PrimePow>& facs, Solution& out) noexcept {
    u64 x_min = p / 4 + 1;
    for (u64 dx = 0; dx < 50000; ++dx) {
        u64 x = x_min + dx;
        u64 r = 4 * x - p;
        u128 x2 = u128(x) * x;
        factor_u64(x, facs);
        if (search_divs_exact(facs.data(), static_cast<int>(facs.size()), 0, 1, x, x2, p, r, out)) return true;
    }
    return false;
}

static bool solve_prime_full(u64 p, const std::vector<ETRule>& rules, std::vector<PrimePow>& facs,
                             Solution& out, bool& used_stage2) noexcept {
    for (const auto& rule : rules) {
        if (rule.matches(p)) {
            u64 x; u256 y, z;
            expand_rule(rule, p, x, y, z);
            out = {p, x, y, z, 0, rule.type, 0, 0};
            used_stage2 = false;
            return true;
        }
    }
    used_stage2 = true;
    if (solve_survivor_exact(p, facs, out))
        return verify_parametric_exact(out.p, out.x, 4 * out.x - out.p, out.u, out.v, out.type);
    return false;
}


#include <gmp.h>
static std::string u256s(const u256& v){ return to_str256(v); }
static bool gmp_ok(u64 p, u64 x, const u256& y, const u256& z){
    mpz_t P,X,Y,Z,L,R,t; mpz_inits(P,X,Y,Z,L,R,t,NULL);
    mpz_set_str(P,std::to_string(p).c_str(),10); mpz_set_str(X,std::to_string(x).c_str(),10);
    mpz_set_str(Y,u256s(y).c_str(),10); mpz_set_str(Z,u256s(z).c_str(),10);
    bool pos = mpz_sgn(X)>0 && mpz_sgn(Y)>0 && mpz_sgn(Z)>0;
    mpz_mul(L,X,Y); mpz_mul(L,L,Z); mpz_mul_ui(L,L,4);
    mpz_mul(R,Y,Z); mpz_mul(t,X,Z); mpz_add(R,R,t); mpz_mul(t,X,Y); mpz_add(R,R,t); mpz_mul(R,R,P);
    bool ok = pos && mpz_cmp(L,R)==0; mpz_clears(P,X,Y,Z,L,R,t,NULL); return ok;
}
// Independent kill-rule audit: given prime n in class idx that some q killed, rebuild an explicit
// Type I / Type II identity of modulus d*q and verify it exactly with GMP.
static bool kill_witness(u64 n, u32 q, u64& wx, u256& wy, u256& wz){
    static constexpr u32 D[] = {4,8,12,20,24,28,36,40,56,60,72,84,120,140,168,180,252,280,360,420,504,840,1260,2520};
    if (n % q == 0) return false; // composite by q: not a prime, never reached for primes
    for (u32 d : D){ u64 M = u64(d)*q, ab = M/4;
      for (u64 a=1;a*a<=ab;++a){ if(ab%a) continue; u64 b=ab/a, s=a+b;
        for (u64 t=1;t*t<=s;++t){ if(s%t) continue; u64 pr[2]={t,s/t};
          for(int i=0;i<2;++i){ u64 val=pr[i];
            { u64 c=val, r=s/c; if ((n + r) % M == 0){ u64 dd=(n+r)/M;
                wx=a*b*dd; wy=u256::mul128(u128(a)*c*dd,n); wz=u256::mul128(u128(b)*c*dd,n);
                if (gmp_ok(n,wx,wy,wz)) return true; } }
            { u64 a2=val, k=s/a2; if ((u128(k)*n + 1) % M == 0){ u64 dd=u64((u128(k)*n+1)/M);
                wx=a2*a*dd; wy=u256(u128(a2)*b*dd); wz=u256::mul128(u128(a)*b*dd,n);
                if (gmp_ok(n,wx,wy,wz)) return true; } }
          } } } }
    return false;
}
static bool g_audit_kills = true;
static std::atomic<u64> g_sol_checked{0}, g_sol_bad{0}, g_kill_checked{0}, g_kill_bad{0}, g_kill_composite{0};

int main(int argc, char** argv) {
    if (argc < 3) {
        std::cerr << "Usage: " << argv[0] << " <lo> <hi> [label] [threads] [--csv]\n";
        return 1;
    }
    const u64 range_lo = std::stoull(argv[1]);
    const u64 range_hi = std::stoull(argv[2]);
    std::string label = "run";
    std::size_t n_threads = std::thread::hardware_concurrency() ? std::thread::hardware_concurrency() : 4;
    bool csv_mode = false;
    for (int i = 3; i < argc; ++i) {
        std::string_view arg = argv[i];
        if (arg == "--csv") csv_mode = true;
        else if (!arg.empty() && arg[0] >= '0' && arg[0] <= '9') n_threads = std::max<std::size_t>(1, std::stoul(std::string(arg)));
        else label = std::string(arg);
    }
    const u64 span = range_hi - range_lo + 1;

    constexpr u64 BLOCK_K = 262144;
    constexpr u64 BLOCK_WORDS = BLOCK_K / 64;
    constexpr u64 WHEEL_PAD_BITS = 2 * kWheelLen + BLOCK_K + 128;
    constexpr u64 WHEEL_WORDS = (WHEEL_PAD_BITS + 63) / 64;

    auto t_prep0 = std::chrono::steady_clock::now();
    std::array<std::vector<u64>, kNumCls> wheel;
    std::array<std::vector<ClassPrimeRules>, kNumCls> sieve_rules;
    std::array<std::vector<PostFilterPrime>, kNumCls> post_filters;
    for (std::size_t c = 0; c < kNumCls; ++c) wheel[c].assign(WHEEL_WORDS, 0ULL);

    u64 proven_rules = 0;
    auto all_qs = sieve_small_primes(std::max(kQSieve, kQFilt));
    for (u32 q : all_qs) {
        auto dead = compute_killed_d2520(q, proven_rules);
        u32 inv2520 = static_cast<u32>(mod_inv_u64(kBaseMod % q, q));
        if (q <= 23) {
            for (std::size_t c = 0; c < kNumCls; ++c) {
                u32 mod_r = kHard18[c] % q;
                for (u32 target = 0; target < q; ++target) {
                    if (!dead[c][target]) continue;
                    u32 k0 = static_cast<u32>((u64((target + q - mod_r) % q) * inv2520) % q);
                    for (u64 k = k0; k < WHEEL_PAD_BITS; k += q) wheel[c][k >> 6] |= (1ULL << (k & 63));
                }
            }
        } else if (q <= kQSieve) {
            for (std::size_t c = 0; c < kNumCls; ++c) {
                ClassPrimeRules cr{q, inv2520, kHard18[c] % q, {}};
                for (u32 target = 0; target < q; ++target) if (dead[c][target]) cr.killed.push_back(target);
                sieve_rules[c].push_back(std::move(cr));
            }
        } else {
            u64 magic = static_cast<u64>((u128(1) << 64) / q);
            for (std::size_t c = 0; c < kNumCls; ++c) {
                PostFilterPrime pf{}; pf.q = q; pf.magic = magic; pf.mask.fill(0ULL);
                for (u32 target = 0; target < q; ++target) if (dead[c][target]) pf.mask[target >> 6] |= (1ULL << (target & 63));
                post_filters[c].push_back(pf);
            }
        }
    }
    for (std::size_t c = 0; c < kNumCls; ++c) {
        std::sort(post_filters[c].begin(), post_filters[c].end(),
                  [](const PostFilterPrime& a, const PostFilterPrime& b) {
                      int ka = 0, kb = 0;
                      for (u64 m : a.mask) ka += popcnt64(m);
                      for (u64 m : b.mask) kb += popcnt64(m);
                      return double(ka) / a.q > double(kb) / b.q;
                  });
    }

    auto et_rules = build_et_rules();
    for (const auto& rule : et_rules) {
        u64 tp = rule.rem + u64(10) * rule.M;
        u64 x; u256 y, z; expand_rule(rule, tp, x, y, z);
        if (!rule.matches(tp) || !verify_exact_128(tp, x, y.lo, z.lo)) return 1;
    }

    for (u64 tv : {range_lo, range_hi > 0 ? range_hi - 1 : u64(0), range_hi}) {
        for (const auto& pf : post_filters[0]) {
            u64 r = tv % pf.q;
            bool exp = (pf.mask[r >> 6] >> (r & 63)) & 1ULL;
            if (pf.is_dead(tv) != exp) { std::cerr << "MAGIC VERIFY FAIL!\n"; return 1; }
        }
    }
    double prep_ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t_prep0).count();

    const u64 k_phase_a_lim = (kSafeStart + kBaseMod - 1) / kBaseMod;
    const u64 phase_a_max = k_phase_a_lim * kBaseMod;
    std::atomic<u64> small_ok{0}, failures{0};
    if (range_lo < phase_a_max) {
        std::vector<PrimePow> facs;
        for (u64 k = 0; k < k_phase_a_lim; ++k) {
            for (u32 rc : kHard18) {
                u64 p = k * kBaseMod + rc;
                if (p <= 7 || p < range_lo || p > range_hi || p >= phase_a_max || !is_prime_u64(p)) continue;
                Solution s{}; bool s2 = false;
                if (solve_prime_full(p, et_rules, facs, s, s2)) { small_ok.fetch_add(1); g_sol_checked++; if(!gmp_ok(p,s.x,s.y,s.z)){ g_sol_bad++; std::cerr<<"BADSOL small p="<<p<<" s2="<<s2<<"\n";} }
                else { failures.fetch_add(1); std::cerr << "FAIL small p=" << p << "\n"; }
            }
        }
    }

    const u64 eff_lo = std::max(range_lo, phase_a_max);
    const u64 k_b_lo = eff_lo / kBaseMod;
    const u64 k_b_hi = (range_hi >= 1) ? ((range_hi - 1) / kBaseMod) : 0;
    const u64 total_k = (k_b_hi >= k_b_lo) ? (k_b_hi - k_b_lo + 1) : 0;
    const u64 num_blocks = (total_k + BLOCK_K - 1) / BLOCK_K;
    const u64 num_work = num_blocks * kNumCls;

    std::atomic<u64> next_work{0}, mr_tested{0}, true_primes{0};
    std::atomic<u64> s1_t1{0}, s1_t2{0}, s2_t1{0}, s2_t2{0}, giant_cnt{0};
    std::mutex rec_mtx;
    Solution hardest{0, 0, 0, 0, 0, 0, 0, 0}, max_z_sol{0, 0, 0, 0, 0, 0, 0, 0}, last_sol{0, 0, 0, 0, 0, 0, 0, 0};
    std::array<u64, 6> cls_primes{}, cls_s2{};

    auto t_run = std::chrono::steady_clock::now();
    {
        std::vector<std::thread> workers;
        workers.reserve(n_threads);
        for (std::size_t tid = 0; tid < n_threads; ++tid) {
            workers.emplace_back([&]() {
                alignas(64) u64 bits[BLOCK_WORDS];
                std::vector<PrimePow> facs; facs.reserve(16);
                u64 l_mr = 0, l_p = 0, l_s1t1 = 0, l_s1t2 = 0, l_s2t1 = 0, l_s2t2 = 0, l_g = 0, l_fail = 0;
                std::array<u64, 6> l_cp{}, l_cs2{};
                Solution l_hard{0, 0, 0, 0, 0, 0, 0, 0}, l_maxz{0, 0, 0, 0, 0, 0, 0, 0}, l_last{0, 0, 0, 0, 0, 0, 0, 0};

                for (;;) {
                    u64 wi = next_work.fetch_add(1, std::memory_order_relaxed);
                    if (wi >= num_work) break;
                    u64 blk = wi / kNumCls;
                    std::size_t c = static_cast<std::size_t>(wi % kNumCls);
                    std::size_t m6 = c % 6;
                    u32 rc = kHard18[c];
                    u64 k_start = k_b_lo + blk * BLOCK_K;
                    u64 k_len = std::min(BLOCK_K, k_b_hi - k_start + 1);
                    u64 n_words = (k_len + 63) / 64;
                    u64 base_mod = k_start * kBaseMod;

                    u64 w_off = k_start % kWheelLen;
                    const u64* wsrc = wheel[c].data() + (w_off >> 6);
                    int sh = static_cast<int>(w_off & 63);
                    if (sh == 0) std::memcpy(bits, wsrc, n_words * sizeof(u64));
                    else { int rsh = 64 - sh; for (u64 w = 0; w < n_words; ++w) bits[w] = (wsrc[w] >> sh) | (wsrc[w + 1] << rsh); }

                    for (const auto& cr : sieve_rules[c]) {
                        u32 q = cr.q, inv = cr.inv2520, bpr = static_cast<u32>((base_mod % q) + cr.mod_r);
                        for (u32 target : cr.killed) {
                            u32 k0 = static_cast<u32>((u64((target + 2u * q - bpr) % q) * inv) % q);
                            for (u64 k = k0; k < k_len; k += q) bits[k >> 6] |= (1ULL << (k & 63));
                        }
                    }

                    const auto& pf_vec = post_filters[c];
                    const std::size_t n_pf = pf_vec.size();
                    u64 tail_mask = (k_len & 63) ? ((1ULL << (k_len & 63)) - 1ULL) : ~0ULL;
                    if (g_audit_kills) for (u64 w = 0; w < n_words; ++w) {
                        u64 kk = bits[w]; if (w + 1 == n_words) kk &= tail_mask;
                        while (kk) { int b = ctz64(kk); kk &= kk - 1;
                            u64 n = base_mod + ((w << 6) + static_cast<u64>(b)) * kBaseMod + rc;
                            if (n < eff_lo || n > range_hi || !is_prime_u64(n)) { continue; }
                            bool ok=false; u64 wx; u256 wy,wz;
                            for (u32 q : all_qs) { if (q > kQSieve) break; if (kill_witness(n,q,wx,wy,wz)) { ok=true; break; } }
                            g_kill_checked++; if(!ok){ g_kill_bad++; std::lock_guard<std::mutex> lk(rec_mtx); std::cerr<<"BADKILL(sieve) p="<<n<<"\n"; }
                        } }
                    for (u64 w = 0; w < n_words; ++w) {
                        u64 avail = ~bits[w];
                        if (w + 1 == n_words) avail &= tail_mask;
                        while (avail) {
                            int b = ctz64(avail);
                            avail &= avail - 1;
                            u64 n = base_mod + ((w << 6) + static_cast<u64>(b)) * kBaseMod + rc;
                            if (n < eff_lo || n > range_hi) continue;
                            bool killed = false;
                            for (std::size_t i = 0; i < n_pf; ++i)
                                if (pf_vec[i].is_dead(n)) { killed = true; break; }
                            if (killed) { if (g_audit_kills && is_prime_u64(n)) { bool ok=false; u64 wx; u256 wy,wz;
                                    for (const auto& pf : pf_vec) if (pf.is_dead(n) && kill_witness(n,pf.q,wx,wy,wz)) { ok=true; break; }
                                    g_kill_checked++; if(!ok){ g_kill_bad++; std::lock_guard<std::mutex> lk(rec_mtx); std::cerr<<"BADKILL(filter) p="<<n<<"\n"; } }
                                continue; }
                            ++l_mr;
                            if (!is_prime_u64(n)) continue;
                            ++l_p;
                            ++l_cp[m6];
                            Solution s{}; bool used_s2 = false;
                            if (solve_prime_full(n, et_rules, facs, s, used_s2)) { g_sol_checked++; if(!gmp_ok(n,s.x,s.y,s.z)){ g_sol_bad++; std::lock_guard<std::mutex> lk(rec_mtx); std::cerr<<"BADSOL p="<<n<<" s2="<<used_s2<<"\n";}
                                if (used_s2) {
                                    ++l_cs2[m6];
                                    if (s.type == 1) ++l_s2t1; else ++l_s2t2;
                                    if (s.dx > l_hard.dx) l_hard = s;
                                } else {
                                    if (s.type == 1) ++l_s1t1; else ++l_s1t2;
                                }
                                if (s.z.hi != 0) ++l_g;
                                if (s.z > l_maxz.z) l_maxz = s;
                                if (n > l_last.p) l_last = s;
                            } else {
                                ++l_fail;
                                std::lock_guard<std::mutex> lock(rec_mtx);
                                std::cerr << "FAIL p=" << n << "\n";
                            }
                        }
                    }
                }
                mr_tested.fetch_add(l_mr, std::memory_order_relaxed);
                true_primes.fetch_add(l_p, std::memory_order_relaxed);
                s1_t1.fetch_add(l_s1t1, std::memory_order_relaxed);
                s1_t2.fetch_add(l_s1t2, std::memory_order_relaxed);
                s2_t1.fetch_add(l_s2t1, std::memory_order_relaxed);
                s2_t2.fetch_add(l_s2t2, std::memory_order_relaxed);
                giant_cnt.fetch_add(l_g, std::memory_order_relaxed);
                failures.fetch_add(l_fail, std::memory_order_relaxed);
                std::lock_guard<std::mutex> lock(rec_mtx);
                for (std::size_t m6 = 0; m6 < 6; ++m6) { cls_primes[m6] += l_cp[m6]; cls_s2[m6] += l_cs2[m6]; }
                if (l_hard.dx > hardest.dx) hardest = l_hard;
                if (l_maxz.z > max_z_sol.z) max_z_sol = l_maxz;
                if (l_last.p > last_sol.p) last_sol = l_last;
            });
        }
        for (auto& th : workers) th.join();
    }
    double run_s = std::chrono::duration<double>(std::chrono::steady_clock::now() - t_run).count();
    int max_dig = digits10_256(max_z_sol.z);
    double bps = double(span) / (run_s * 1e9);

    if (csv_mode) {
        std::cout << label << "," << range_lo << "," << range_hi << "," << span
                  << "," << std::fixed << std::setprecision(3) << run_s
                  << "," << std::setprecision(2) << bps
                  << "," << n_threads
                  << "," << small_ok.load()
                  << "," << mr_tested.load() << "," << true_primes.load()
                  << "," << s1_t1.load() << "," << s1_t2.load()
                  << "," << s2_t1.load() << "," << s2_t2.load()
                  << "," << giant_cnt.load() << "," << max_dig
                  << "," << hardest.dx << "," << hardest.p
                  << "," << max_z_sol.p << "," << max_z_sol.x
                  << "," << to_str256(max_z_sol.y) << "," << to_str256(max_z_sol.z)
                  << "," << last_sol.p << "," << last_sol.x
                  << "," << to_str256(last_sol.y) << "," << to_str256(last_sol.z)
                  << "," << cls_primes[0] << "," << cls_primes[1] << "," << cls_primes[2]
                  << "," << cls_primes[3] << "," << cls_primes[4] << "," << cls_primes[5]
                  << "," << cls_s2[0] << "," << cls_s2[1] << "," << cls_s2[2]
                  << "," << cls_s2[3] << "," << cls_s2[4] << "," << cls_s2[5]
                  << "," << failures.load() << "\n";
    } else {
        std::cout << "[v9/" << label << "] [" << range_lo << ", " << range_hi << "] | threads=" << n_threads
                  << " | prep=" << std::fixed << std::setprecision(0) << prep_ms << "ms"
                  << " | run=" << std::setprecision(2) << run_s << "s | " << bps << " B/s"
                  << " | mr=" << mr_tested.load()
                  << " primes=" << true_primes.load() << " (S2=" << (s2_t1.load()+s2_t2.load())
                  << ", >128b=" << giant_cnt.load() << ", max_dig=" << max_dig
                  << ", max_dx=" << hardest.dx << ") FAILS=" << failures.load() << "\n";
        std::cout << "  proven_d2520_rules=" << proven_rules << " | Mordell6 surv=[";
        for (int i = 0; i < 6; ++i) std::cout << cls_primes[i] << (i < 5 ? "," : "]\n");
        if (max_z_sol.p > 0)
            std::cout << "  LARGEST_Z: 4/" << max_z_sol.p << " = 1/" << max_z_sol.x << " + 1/"
                      << to_str256(max_z_sol.y) << " + 1/" << to_str256(max_z_sol.z) << "\n";
    }
    std::cout << "AUDIT sol_checked="<<g_sol_checked<<" sol_bad="<<g_sol_bad<<" kill_checked_primes="<<g_kill_checked<<" kill_bad="<<g_kill_bad<<"\n";
    return failures.load() == 0 ? 0 : 2;
}
