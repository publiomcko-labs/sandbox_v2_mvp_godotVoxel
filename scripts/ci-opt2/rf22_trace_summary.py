"""Summarize RF22 diagnostic events without claiming physical qualification."""
import argparse
import collections
import gzip
import json
from pathlib import Path


def summarize(stream):
    counts = collections.Counter()
    first = {}
    last = {}
    previous = 0
    byte_count = 0
    footer = None
    for raw in stream:
        seq, tick, kind, body = raw.decode("utf-8").rstrip("\n").split("|", 3)
        seq, tick = int(seq), int(tick)
        if footer is not None or seq != previous + 1:
            raise ValueError("invalid sequence or data after footer")
        previous = seq
        if kind == "F":
            fields = body.split("|")
            if int(fields[1]) != byte_count:
                raise ValueError("footer byte count mismatch")
            footer = dict(status=fields[0], bytes=byte_count,
                          overhead_ns=int(fields[2]), step_ns=int(fields[3]),
                          reason=fields[4] if len(fields)>4 else None)
        else:
            byte_count += len(raw)
            event = body.split("|",1)[0] if kind in ("W","E") else kind
            if event.startswith("RF22"):
                counts[event] += 1
                first.setdefault(event, tick)
                last[event] = tick
    return dict(status="OBSERVATIONAL" if footer and footer["status"]=="COMPLETE"
                else "INCOMPLETE", footer=footer, counts=dict(counts),
                first_tick=first, last_tick=last,
                physical_qualification="NOT_EVALUATED")


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("trace",type=Path)
    p.add_argument("output",type=Path)
    args=p.parse_args()
    opener=gzip.open if args.trace.suffix==".gz" else open
    with opener(args.trace,"rb") as stream:
        report=summarize(stream)
    args.output.write_text(json.dumps(report,indent=2),encoding="utf-8")
    return 0 if report["status"]=="OBSERVATIONAL" else 2


if __name__=="__main__":
    raise SystemExit(main())
