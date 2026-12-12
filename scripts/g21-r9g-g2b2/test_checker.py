#!/usr/bin/env python3
from check import KEYS, short, metric, validate_counters
def row(mode,n):
    r={k:0 for k in KEYS}
    r.update({k:False for k in ("g2a_fast_sweep_enabled","g2d_cache_requested","g2c_enabled","g2c_profile_enabled")})
    r.update(g2b_enabled=mode=="ON",g2b_profile_enabled=True)
    for k,v in dict(ticks=n,scheduled=n,normal_turns=n if mode=="OFF" else n//2,priority_turns=0 if mode=="OFF" else n-n//2,parcel_ticks=3*n,small_ticks=n,medium_ticks=n,large_ticks=n,small_litre_ticks=5*n,medium_litre_ticks=10*n,large_litre_ticks=30*n,emitted_litres=40*n,absorbed_litres=30*n,attempts=n,merges=n,small_pair_merges=n,step_ms=2.5*n,motion_ms=1.5*n).items():
        r[short(k)]=v
    return r
for mode in ("OFF","ON"):
    a,b=row(mode,2),row(mode,4)
    validate_counters(a,{k:0 for k in KEYS},mode)
    validate_counters(b,a,mode)
    t=metric([a,b],a)
    assert t["parcel_ticks_per_tick"]==3 and t["small_ticks_per_tick"]==1 and t["mobile_litres_per_tick"]==45 and t["step_ms_per_tick"]==2.5
    for key in ("parcel_ticks","small_litre_ticks","priority_turns","merges"):
        bad=dict(b);bad[short(key)]+=100
        try: validate_counters(bad,a,mode)
        except ValueError: pass
        else: raise AssertionError("accepted malformed "+key)
print("G2B2_CHECKER_COUNTER_CONTRACT_PASS")
