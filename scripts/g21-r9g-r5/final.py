#!/usr/bin/env python3
import csv,sys
from pathlib import Path
with Path(sys.argv[1]).open(encoding="utf-8",newline="") as f:
    rows=list(csv.DictReader(f))
if len(rows)!=3:
    raise SystemExit("expected three ON/OFF pairs")
counters=[tuple(int(row[k]) for k in ("accepted","litres","remap")) for row in rows]
if any(c!=counters[0] for c in counters):
    raise SystemExit(f"non-deterministic accepted relay: {counters}")
if counters[0][0]<2 or counters[0][1]<33:
    raise SystemExit("real positive relay not demonstrated")
print(f"R9G_R5_DIRECT_RELAY_STABLE accepted={counters[0][0]} litres={counters[0][1]} remap={counters[0][2]}")
