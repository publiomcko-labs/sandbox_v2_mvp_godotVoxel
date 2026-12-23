"""Exact-source patch for owner's GEO7 module; validate every file before writing."""
from pathlib import Path
import argparse
import hashlib
import json
import os
import subprocess
import tempfile

PLAN = Path(__file__).with_name("collider_engine_patch.json")
BASE = "2ac9f5f8a8219bf499314cc0fad54ffc47df908f"

def sha(data):
    return hashlib.sha256(data).hexdigest()

def plan_changes(root, plan):
    # Existing custom journal and untouched storage files are also authenticated.
    for path, digest in plan["required"].items():
        if sha((root / path).read_bytes()) != digest:
            raise RuntimeError(f"Dependency differs from owner inventory: {path}")
    proposed = {}
    states = set()
    for file in plan["files"]:
        path = root / file["path"]
        raw = path.read_bytes() if path.exists() else None
        if raw is not None and sha(raw) == file["after"]:
            states.add("applied")
            continue
        if (sha(raw) if raw is not None else None) != file["before"]:
            raise RuntimeError(f"Source differs from owner inventory: {file['path']}")
        states.add("original")
        newline = file["newline"]
        content = (raw or b"").decode("utf-8").replace("\r\n", "\n")
        lines = content.splitlines(keepends=True)
        # Exact line-offset hunks; no fuzzy/context matching or silent patch offset.
        for h in reversed(file["hunks"]):
            i = h["offset"]
            if lines[i:i+len(h["old"])] != h["old"]:
                raise RuntimeError(f"Hunk differs: {file['path']}:{i+1}")
            lines[i:i+len(h["old"])] = h["new"]
        output = "".join(lines).replace("\n", newline).encode("utf-8")
        if sha(output) != file["after"]:
            raise RuntimeError(f"Postimage differs: {file['path']}")
        proposed[path] = (raw, output)
    if len(states) != 1:
        raise RuntimeError("Partially applied patch; restore exact before/after images before retry.")
    return proposed

def atomic_write(path, data):
    path.parent.mkdir(parents=True, exist_ok=True)
    fd, tmp = tempfile.mkstemp(dir=path.parent, prefix=".geo7-collider-")
    try:
        with os.fdopen(fd, "wb") as f:
            f.write(data)
        os.replace(tmp, path)
    finally:
        if os.path.exists(tmp):
            os.unlink(tmp)

def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("module", type=Path)
    parser.add_argument("--check", action="store_true")
    parser.add_argument("--backup", type=Path)
    args = parser.parse_args()
    root = args.module.resolve()
    git = lambda *a: subprocess.check_output(["git","-C",str(root),*a],text=True).rstrip("\n\r")
    if git("rev-parse","HEAD") != BASE or Path(git("rev-parse","--show-toplevel")).resolve() != root:
        raise RuntimeError("Expected the exact pinned Voxel Tools module checkout.")
    plan = json.loads(PLAN.read_text(encoding="utf-8"))
    allowed = set(plan["required"]) | {f["path"] for f in plan["files"]}
    for line in git("status","--porcelain","--untracked-files=all").splitlines():
        if line[3:] not in allowed or " -> " in line:
            raise RuntimeError(f"Unexpected module change: {line}")
    proposed = plan_changes(root, plan)
    print(f"DOM8C ENGINE PATCH CHECK PASS files={len(plan['files'])} state={'original' if proposed else 'applied'}")
    if args.check or not proposed:
        return
    if args.backup is None:
        raise RuntimeError("Specify --backup for the original custom source files.")
    backup = args.backup.resolve()
    if backup.exists():
        raise RuntimeError("Backup directory already exists.")
    backup.mkdir(parents=True)
    for path,(before,_) in proposed.items():
        if before is not None:
            q=backup/path.relative_to(root)
            q.parent.mkdir(parents=True,exist_ok=True)
            q.write_bytes(before)
    (backup/"plan.json").write_bytes(PLAN.read_bytes())
    written = []
    try:
        for path,(before,after) in proposed.items():
            atomic_write(path,after)
            written.append((path,before))
        assert not plan_changes(root,plan)
    except BaseException:
        for path,before in reversed(written):
            if before is None:
                path.unlink()
            else:
                atomic_write(path,before)
        raise
    print("DOM8C ENGINE PATCH APPLIED",len(proposed))

if __name__ == "__main__":
    main()
