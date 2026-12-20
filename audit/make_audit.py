#!/usr/bin/env python3
"""Derive audit/es_v9_audit.cpp from src/es_v9.cpp.
Usage: python3 audit/make_audit.py src/es_v9.cpp audit/es_v9_audit.cpp
"""
import sys,re
s=open(sys.argv[1]).read()
# 1) GMP exact checker + kill-rule auditor
helper = r'''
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
static std::atomic<u64> g_sol_checked{0}, g_sol_bad{0}, g_kill_checked{0}, g_kill_bad{0}, g_kill_composite{0};
'''
s=s.replace("int main(int argc, char** argv) {", helper+"\nint main(int argc, char** argv) {",1)
# 2) verify every solution in Phase A
s=s.replace('if (solve_prime_full(p, et_rules, facs, s, s2)) small_ok.fetch_add(1);',
 'if (solve_prime_full(p, et_rules, facs, s, s2)) { small_ok.fetch_add(1); g_sol_checked++; if(!gmp_ok(p,s.x,s.y,s.z)){ g_sol_bad++; std::cerr<<"BADSOL small p="<<p<<" s2="<<s2<<"\\n";} }')
# 3) verify every solution in Phase B
s=s.replace('if (solve_prime_full(n, et_rules, facs, s, used_s2)) {',
 'if (solve_prime_full(n, et_rules, facs, s, used_s2)) { g_sol_checked++; if(!gmp_ok(n,s.x,s.y,s.z)){ g_sol_bad++; std::lock_guard<std::mutex> lk(rec_mtx); std::cerr<<"BADSOL p="<<n<<" s2="<<used_s2<<"\\n";}',1)
# 4) audit every KILLED candidate: if prime, must have an explicit d*q witness for the killing q
old='''                    for (u64 w = 0; w < n_words; ++w) {
                        u64 avail = ~bits[w];'''
new='''                    if (g_audit_kills) for (u64 w = 0; w < n_words; ++w) {
                        u64 kk = bits[w]; if (w + 1 == n_words) kk &= tail_mask;
                        while (kk) { int b = ctz64(kk); kk &= kk - 1;
                            u64 n = base_mod + ((w << 6) + static_cast<u64>(b)) * kBaseMod + rc;
                            if (n < eff_lo || n > range_hi || !is_prime_u64(n)) { continue; }
                            bool ok=false; u64 wx; u256 wy,wz;
                            for (u32 q : all_qs) { if (q > kQSieve) break; if (kill_witness(n,q,wx,wy,wz)) { ok=true; break; } }
                            g_kill_checked++; if(!ok){ g_kill_bad++; std::lock_guard<std::mutex> lk(rec_mtx); std::cerr<<"BADKILL(sieve) p="<<n<<"\\n"; }
                        } }
                    for (u64 w = 0; w < n_words; ++w) {
                        u64 avail = ~bits[w];'''
assert old in s; s=s.replace(old,new,1)
old2='''                            if (killed) continue;'''
new2='''                            if (killed) { if (g_audit_kills && is_prime_u64(n)) { bool ok=false; u64 wx; u256 wy,wz;
                                    for (const auto& pf : pf_vec) if (pf.is_dead(n) && kill_witness(n,pf.q,wx,wy,wz)) { ok=true; break; }
                                    g_kill_checked++; if(!ok){ g_kill_bad++; std::lock_guard<std::mutex> lk(rec_mtx); std::cerr<<"BADKILL(filter) p="<<n<<"\\n"; } }
                                continue; }'''
assert old2 in s; s=s.replace(old2,new2,1)
s=s.replace("static std::atomic<u64> g_sol_checked","static bool g_audit_kills = true;\nstatic std::atomic<u64> g_sol_checked",1)
# 5) report
s=s.replace("    return failures.load() == 0 ? 0 : 2;\n}",
 '    std::cout << "AUDIT sol_checked="<<g_sol_checked<<" sol_bad="<<g_sol_bad<<" kill_checked_primes="<<g_kill_checked<<" kill_bad="<<g_kill_bad<<"\\n";\n    return failures.load() == 0 ? 0 : 2;\n}')
# 6) mutation hook: -DINJECT_BUG marks a wrong residue dead (the audit must catch it)
old_m="    for (auto& v : dead) { v.assign(q, 0); v[0] = 1; }"
assert old_m in s
s=s.replace(old_m, old_m+"\n#ifdef INJECT_BUG\n    if (q == 29) for (auto& v : dead) v[1] = 1;  // deliberately wrong kill, for mutation testing\n#endif",1)
open(sys.argv[2],'w').write(s)
