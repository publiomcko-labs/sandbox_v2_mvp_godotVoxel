#!/usr/bin/env python3
"""DFL1 paired static survey: frame-start intervals, not first photons."""
import argparse, csv, json, math, statistics
from pathlib import Path

def metrics(csv_path):
    with open(csv_path,encoding="utf-8") as f:
        rows=list(csv.DictReader(f))
    values=sorted(float(row["interval_ms"]) for row in rows if float(row["interval_ms"])>0)
    assert len(values)>1000, "not enough measured frames"
    def pct(p): return values[min(len(values)-1,math.ceil(p*len(values))-1)]
    return {"frames":len(values),"mean_fps":1000/(sum(values)/len(values)),
            "p95_ms":pct(0.95),"p99_ms":pct(0.99),"max_ms":values[-1],
            "spikes_gt20":sum(x>20 for x in values),
            "spikes_gt33":sum(x>33 for x in values)}
def main():
    p=argparse.ArgumentParser()
    p.add_argument("--root",type=Path,required=True)
    a=p.parse_args()
    on=metrics(a.root/"survey_on"/"frames.csv")
    off=metrics(a.root/"survey_off"/"frames.csv")
    profiles={}
    for path in a.root.glob("*/metadata.json"):
        obj=json.loads(path.read_text(encoding="utf-8-sig"))
        assert obj["generator_version"]=="v3_4_dfl_static_v1"
        profiles[path.parent.name]=obj
    assert on["frames"]>1000 and off["frames"]>1000
    assert len(profiles)==9, f"expected 9 profiles, got {list(profiles)}"
    assert len({m["seed"] for m in profiles.values()})==1
    assert len({m["profile"] for m in profiles.values()})==1
    assert all(m["surface"]["individual_hydraulic_ticks"]==0 for m in profiles.values() if m["visible"])
    for name,obj in profiles.items():
        if obj["visible"]:
            s=obj["surface"]
            assert s["water_after_terrain_ms"] is not None
            assert s["water_after_terrain_ms"]<=1000
            assert s["publication_p95_ms"]<=1
    delta={"fps_loss_pct":(off["mean_fps"]-on["mean_fps"])*100/off["mean_fps"],
           "p95_ms_increase":on["p95_ms"]-off["p95_ms"],
           "p99_ms_increase":on["p99_ms"]-off["p99_ms"]}
    result={"on":on,"off":off,"delta":delta,
            "cold":[{"name":n,"boot_to_water_ms":v["surface"].get("first_water_uptime_ms"),
                     "water_after_terrain_ms":v["surface"].get("water_after_terrain_ms")}
                    for n,v in profiles.items() if n.startswith("cold_")],
            "note":"GPU present-time and full 360 degree coverage not claimed"}
    (a.root/"dfl1-results.json").write_text(json.dumps(result,indent=2),encoding="utf-8")
    print(json.dumps(result,indent=2))
    assert delta["fps_loss_pct"]<=5.0, "FPS cost gate failed"
    assert delta["p95_ms_increase"]<=2.0, "p95 gate failed"
    assert delta["p99_ms_increase"]<=4.0, "p99 gate failed"
    print("DFL1_STATIC_PAIR_PASS")
if __name__=="__main__":main()
