"""Structural C/D/E audit. Not a physical qualification."""
import argparse
import gzip
import json
from collections import Counter
from pathlib import Path


def audit(lines):
    counts=Counter()
    previous=0
    complete=False
    selected=set()
    for raw in lines:
        seq,tick,kind,body=raw.rstrip("\n").split("|",3)
        seq,tick=int(seq),int(tick)
        if complete or seq!=previous+1:
            raise ValueError("invalid sequence")
        previous=seq
        f=body.split("|")
        name=f[0]
        if kind=="F":
            if name!="COMPLETE": raise ValueError("incomplete trace")
            complete=True
        if kind not in ("W","E") or not name.startswith(("RF22C_","RF22D_","RF22E_")):
            continue
        counts[name]+=1
        if name=="RF22C_ADMISSION":
            limit,available,intake,residual,before,after=map(int,f[3:9])
            p=f[-1].split(",")
            if p[:2]!=["P","W"]: raise ValueError("missing parcel")
            if not (0<=intake<=available and residual>=0 and
                    intake+residual==int(p[4]) and after-before==intake):
                raise ValueError("admission mass mismatch")
            if intake and after>limit: raise ValueError("admission exceeds limit")
        elif name=="RF22D_SELECTED":
            selected.add(tuple(map(int,f[1:6])))
        elif name=="RF22D_SURVEY_ENTER":
            t,rev,x,y,z=map(int,f[1:6])
            if (t,x,y,z,rev) not in selected:
                raise ValueError("survey without selected region")
        elif name=="RF22D_CAPACITY":
            owners=[x.split(",") for x in f if x.startswith("R,")]
            if len(owners)!=2 or owners[0][1]!="B" or owners[1][1]!="A":
                raise ValueError("capacity transaction sides")
            a,b=owners
            if a[2:5]!=b[2:5]:
                raise ValueError("capacity publication changed identity or mass")
        elif name=="RF22E_TRANSFER":
            amount,retained,relayed,moved=map(int,f[5:9])
            if min(amount,retained,relayed,moved)<0 or retained+relayed!=moved or moved>amount:
                raise ValueError("interface transfer mismatch")
    if not complete: raise ValueError("missing footer")
    return {"status":"STRUCTURAL_ONLY","counts":dict(counts),
            "physical_qualification":"NOT_EVALUATED",
            "coverage":{k: any(n.startswith("RF22"+k+"_") for n in counts) for k in "CDE"}}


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
