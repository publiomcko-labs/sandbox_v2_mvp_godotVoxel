#!/usr/bin/env python3
import csv,re,sys
from pathlib import Path
path=Path(sys.argv[1])
matches=[re.fullmatch(r"R9G_DIRECT_RELAY accepted=(\d+) litres=(\d+) remap=(\d+)",l) for l in path.read_text(encoding="utf-8").splitlines()]
matches=[m for m in matches if m]
if len(matches)!=1:
    raise SystemExit("expected exactly one direct relay receipt")
accepted,litres,remap=map(int,matches[0].groups())
if accepted<2 or litres<33 or remap>accepted:
    raise SystemExit("insufficient actually accepted relay, or incorrect remap count")
with Path(sys.argv[3]).open("a",encoding="utf-8",newline="") as f:
    csv.writer(f).writerow([int(sys.argv[2]),accepted,litres,remap])
print(f"R9G_R5_DIRECT_RELAY_POSITIVE rep={sys.argv[2]} accepted={accepted} litres={litres} remap={remap}")
