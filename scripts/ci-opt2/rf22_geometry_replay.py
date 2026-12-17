"""Extract exact RF22 proof lattices; reject malformed or incomplete traces.
Offline only: this does not certify a Native physical replay.
"""
import argparse
import gzip
import json
import math
from pathlib import Path


def extract(lines):
    lattices = {}
    references = []
    previous = 0
    complete = False
    for line in lines:
        seq, tick, kind, body = line.rstrip("\n").split("|", 3)
        seq, tick = int(seq), int(tick)
        if complete or seq != previous + 1:
            raise ValueError("invalid trace sequence")
        previous = seq
        if kind == "RF22_GEOMETRY":
            fields = body.split("|")
            stage = fields[0]
            rev, epoch, x, y, z, nx, ny, nz = map(int, fields[1:9])
            if stage not in ("SWEEP", "LOCAL_FLOOR") or min(nx, ny, nz) <= 0:
                raise ValueError("invalid lattice header")
            values = list(map(float, fields[9:]))
            if len(values) != nx * ny * nz or not all(map(math.isfinite, values)):
                raise ValueError("invalid lattice payload")
            lattices[seq] = dict(stage=stage, revision=rev, epoch=epoch,
                                 origin=[x,y,z], dimensions=[nx,ny,nz],
                                 order="zyx_x_fastest", sdf=values)
        elif kind == "W" and body.startswith("RF22_GEOMETRY_REF|"):
            fields = body.split("|")
            if len(fields) != 6 or not fields[5].startswith("P,W,"):
                raise ValueError("invalid geometry reference")
            target = int(fields[1])
            lattice = lattices.get(target)
            if lattice is None or target >= seq:
                raise ValueError("unresolved geometry reference")
            if (fields[2], int(fields[3]), int(fields[4])) != (
                lattice["stage"], lattice["revision"], lattice["epoch"]
            ):
                raise ValueError("geometry identity mismatch")
            references.append(dict(sequence=seq, tick=tick, capture=target,
                                   parcel_record=fields[5]))
        elif kind == "F":
            if body.split("|")[0] != "COMPLETE":
                raise ValueError("incomplete trace")
            complete = True
    if not complete:
        raise ValueError("missing complete footer")
    return dict(schema="rf22-lattice-v1", lattices=lattices, references=references)


def interpolate(lattice, point):
    """Trilinear interpolation of the captured lattice, not a world query."""
    coords = [p-o for p,o in zip(point, lattice["origin"])]
    ix, iy, iz = map(math.floor, coords)
    nx, ny, nz = lattice["dimensions"]
    if not (0 <= ix < nx-1 and 0 <= iy < ny-1 and 0 <= iz < nz-1):
        raise ValueError("point outside captured interpolation cells")
    fx, fy, fz = [p-math.floor(p) for p in coords]
    result = 0.0
    for dz in (0,1):
        for dy in (0,1):
            for dx in (0,1):
                index = ((iz+dz)*ny+iy+dy)*nx+ix+dx
                result += lattice["sdf"][index] * (
                    fx if dx else 1-fx) * (fy if dy else 1-fy) * (fz if dz else 1-fz)
    return result


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("trace", type=Path)
    parser.add_argument("output", type=Path)
    args = parser.parse_args()
    opener = gzip.open if args.trace.suffix == ".gz" else open
    with opener(args.trace, "rt", encoding="utf-8") as stream:
        result = extract(stream)
    args.output.write_text(json.dumps(result, allow_nan=False), encoding="utf-8")


if __name__ == "__main__":
    main()
