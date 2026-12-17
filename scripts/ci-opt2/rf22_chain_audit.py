"""Audit synchronous RF22 proof chains and split/merge mass lineage."""
import argparse
import gzip
import json
from pathlib import Path

CHAINS = {
    "A": ("RF22A_BEGIN", "RF22A_NATIVE_BEGIN", "RF22A_NATIVE_PROOF", "RF22A_TRIAL"),
    "B": ("RF22B_BEGIN", "RF22B_NATIVE_BEGIN", "RF22B_NATIVE_END",
          "RF22B_SERVICE", "RF22B_RETENTION_FINAL"),
}
EVENTS = {name: family for family, names in CHAINS.items() for name in names}
EVENTS.update({"RF22B_OBSERVATION": "B", "RF22_GEOMETRY_ATTEMPT": None})


def audit(lines):
    attempts, captures, lineage = {}, set(), []
    previous = 0
    complete = False
    for raw in lines:
        seq, tick, kind, body = raw.rstrip("\n").split("|", 3)
        seq, tick = int(seq), int(tick)
        if complete or seq != previous + 1:
            raise ValueError("invalid sequence")
        previous = seq
        fields = body.split("|")
        name = fields[0]
        if kind == "RF22_GEOMETRY":
            captures.add(seq)
        elif kind == "W" and name in EVENTS:
            aid = int(fields[1])
            parcel = fields[-1].split(",")
            if parcel[:2] != ["P", "W"]:
                raise ValueError("missing parcel witness")
            pid = int(parcel[2])
            if name in ("RF22A_BEGIN", "RF22B_BEGIN"):
                if aid != seq or aid in attempts:
                    raise ValueError("invalid attempt identity")
                attempts[aid] = dict(family=EVENTS[name], parcel=pid, events=[])
            if aid not in attempts:
                # Direct modular producer calls have no Motion parent.
                if aid == 0 and name in ("RF22A_NATIVE_BEGIN","RF22A_NATIVE_PROOF",
                        "RF22B_NATIVE_BEGIN","RF22B_NATIVE_END","RF22_GEOMETRY_ATTEMPT"):
                    continue
                raise ValueError("orphan proof event")
            entry = attempts[aid]
            if name != "RF22_GEOMETRY_ATTEMPT" and pid != entry["parcel"]:
                raise ValueError("parcel identity mismatch")
            if EVENTS[name] not in (None, entry["family"]):
                raise ValueError("proof family mismatch")
            if name == "RF22_GEOMETRY_ATTEMPT":
                target = int(fields[2])
                if target not in captures or target >= seq:
                    raise ValueError("unresolved geometry")
            entry["events"].append(name)
        elif kind == "E" and name in ("SPLIT", "MERGE"):
            before, after = [], []
            for field in fields[1:]:
                p = field.split(",")
                if p[0] == "P":
                    if p[1] not in ("B","A"):
                        raise ValueError("invalid lineage side")
                    (before if p[1]=="B" else after).append((int(p[2]),int(p[4])))
            expected = (1,2) if name=="SPLIT" else (2,1)
            if (len(before),len(after)) != expected:
                raise ValueError("invalid lineage arity")
            if sum(v for _,v in before)!=sum(v for _,v in after):
                raise ValueError("lineage mass mismatch")
            if any(v<=0 for _,v in before+after):
                raise ValueError("invalid lineage mass")
            lineage.append(dict(sequence=seq,tick=tick,kind=name,before=before,after=after))
        elif kind == "F":
            if name != "COMPLETE":
                raise ValueError("incomplete trace")
            complete = True
    if not complete:
        raise ValueError("missing footer")
    for aid, entry in attempts.items():
        expected = CHAINS[entry["family"]]
        actual = tuple(e for e in entry["events"] if e in expected)
        if actual != expected:
            raise ValueError(f"incomplete or reordered proof chain {aid}")
    return dict(status="STRUCTURAL_ONLY", attempts=attempts, lineage=lineage,
                physical_qualification="NOT_EVALUATED")


def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("trace",type=Path)
    p.add_argument("output",type=Path)
    a=p.parse_args()
    opener=gzip.open if a.trace.suffix==".gz" else open
    with opener(a.trace,"rt",encoding="utf-8") as stream:
        report=audit(stream)
    a.output.write_text(json.dumps(report,indent=2),encoding="utf-8")


if __name__=="__main__":
    main()
