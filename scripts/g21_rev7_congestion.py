#!/usr/bin/env python3
"""Qualify rev7 congestion using the complete F9 ledger, not the UI sample."""
import argparse
import json
import math
from pathlib import Path
import zipfile

def require(ok, reason):
    if not ok:
        raise ValueError(reason)

def whole(value):
    require(type(value) in (int, float) and math.isfinite(value)
            and int(value) == value and value >= 0, "invalid nonnegative integer")
    return int(value)

def audit(meta, f9, runtime, legacy=False):
    f = meta["final"]
    o = f9["owners"]
    require(f9["schema"] == "sandbox_rpl2_f9_v1"
            and f9["runtime_source_sha"] == runtime, "F9 identity mismatch")
    require(meta["reconstruction_sim_ticks"] == 5220
            and meta["replayed_edit_count"] == 7
            and f9["revision"] == o["revision"] == f["revision"] == 7
            and f["ledger_exact"] is True and o["ledger_exact"] is True,
            "final revision, horizon or ledger mismatch")
    openings = {x["id"]: x["source"] for x in o["openings"]}
    require(len(openings) == len(o["openings"]), "duplicate mouth ID")
    primary_mouths = {k for k, v in openings.items() if v == o["primary_owner"]}
    require(bool(primary_mouths), "missing primary mouth")
    ids = set()
    primary = secondary = 0
    for p in o["parcels"]:
        pid = whole(p["id"])
        litres = whole(p["litres"])
        require(pid not in ids and litres > 0, "duplicate or empty parcel")
        ids.add(pid)
        require(p["source_opening"] in openings, "unresolved mouth")
        require(p["material"] == "hydro:water", "unexpected material")
        if p["source_opening"] in primary_mouths:
            primary += litres
        else:
            secondary += litres
    mobile = whole(o["parcel_litres"])
    require(primary + secondary == mobile == whole(f["parcel_litres"]),
            "incomplete F9 inventory or mobile balance")
    require(whole(o["primary_litres"]) == whole(f["source_litres"])
            and whole(o["reservoir_litres"]) == whole(f["reservoir_litres"])
            and whole(o["initial_litres"]) + whole(o["injected_litres"])
                == whole(o["reservoir_litres"]) + mobile,
            "final F9/metadata or global mass balance")
    if not legacy:
        inv = meta["final_inventory"]
        require(whole(inv["count"]) == len(ids)
                and whole(inv["primary_litres"]) == primary
                and whole(inv["secondary_litres"]) == secondary
                and whole(inv["total_litres"]) == mobile,
                "final aggregate/F9 inventory mismatch")
        require(meta["final_capture"]["revision"] == 7
                and meta["final_capture"]["ticks"] == 5220
                and whole(meta["final_capture"]["mobile_litres"]) == mobile,
                "final capture not matched to final state")
    samples = meta["reconstruction_samples"]
    last_time = -1.0
    for s in samples:
        time = float(s["simulated_after_edit_s"])
        require(math.isfinite(time) and last_time <= time <= 261, "sample order/horizon")
        last_time = time
        total = whole(s["parcel_litres"])
        sec = whole(s["secondary_mobile_litres"])
        require(sec <= total, "negative primary inventory")
        if not legacy:
            require(whole(s["primary_mobile_litres"]) + sec == total
                    and whole(s["inventory_litres"]) == total
                    and whole(s["inventory_count"]) == whole(s["moving"]),
                    "sample inventory incomplete or unbalanced")
    starts = [s for s in samples if s["simulated_after_edit_s"] <= 241]
    require(bool(starts), "missing final-window start")
    start = starts[-1]
    start_primary = whole(start["parcel_litres"]) - whole(start["secondary_mobile_litres"])
    growth = primary - start_primary
    elapsed = meta["reconstruction_sim_ticks"] / 20 - start["simulated_after_edit_s"]
    require(elapsed > 0, "empty final window")
    lps = (whole(start["primary_litres"]) - whole(f["source_litres"])) / elapsed
    require(lps > 0, "nonpositive feeder rate")
    tolerance = math.ceil(lps)
    return dict(runtime=runtime, complete_parcel_count=len(ids),
                summary_parcel_count=len(f["parcels"]), primary_mobile_litres=primary,
                secondary_mobile_litres=secondary, mobile_litres=mobile,
                start_primary_mobile_litres=start_primary, late_primary_backlog_growth=growth,
                late_source_lps=lps, tolerance_litres=tolerance,
                late_window_start_s=start["simulated_after_edit_s"],
                status="PASS" if growth <= tolerance else "FAIL_CONGESTION")

def load(source):
    source = Path(source)
    if source.is_file():
        with zipfile.ZipFile(source) as z:
            entries = [json.loads(z.read(n).decode("utf-8-sig"))
                       for n in z.namelist() if n.endswith(".json")]
    else:
        entries = [json.loads(p.read_text(encoding="utf-8-sig"))
                   for p in source.rglob("*.json")]
    m = [v for v in entries if isinstance(v, dict) and "reconstruction_samples" in v]
    f = [v for v in entries if isinstance(v, dict) and v.get("schema") == "sandbox_rpl2_f9_v1"]
    require(len(m) == len(f) == 1, "ambiguous or missing metadata/F9")
    return m[0], f[0]

def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("evidence")
    parser.add_argument("--runtime", required=True)
    parser.add_argument("--out", required=True)
    parser.add_argument("--legacy", action="store_true",
                        help="historical reanalysis only; cannot qualify a new candidate")
    args = parser.parse_args()
    try:
        result = audit(*load(args.evidence), args.runtime, args.legacy)
        if args.legacy and result["status"] == "PASS":
            result["status"] = "LEGACY_NOT_QUALIFIED"
    except (ValueError, KeyError, TypeError, OSError, zipfile.BadZipFile) as e:
        result = dict(status="FAIL_INVENTORY", reason=str(e))
    Path(args.out).write_text(json.dumps(result, indent=2) + "\n", encoding="utf-8")
    print(json.dumps(result, sort_keys=True))
    return 0 if result["status"] == "PASS" else 1

if __name__ == "__main__":
    raise SystemExit(main())
