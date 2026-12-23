"""Exact normalized upstream source patch; preserve original LF/CRLF bytes."""
import argparse
import hashlib
import json
from pathlib import Path
import subprocess
import os
import tempfile

PLAN = Path(__file__).with_name("raw_motion_engine_patch.json")

def digest(data):
    return hashlib.sha256(data).hexdigest()

def normalized(raw):
    if raw is None:
        return None, b"\n"
    if b"\r\n" in raw:
        text = raw.replace(b"\r\n", b"\n")
        if b"\r" in text or text.count(b"\n") != raw.count(b"\r\n"):
            raise RuntimeError("Mixed newline format")
        return text, b"\r\n"
    if b"\r" in raw:
        raise RuntimeError("Unsupported line endings")
    return raw, b"\n"

def preflight(root, plan):
    for item in plan.get("unchanged",[]):
        raw, _ = normalized((root / item["path"]).read_bytes())
        if digest(raw) != item["sha256"]:
            raise RuntimeError("Unchanged producer mismatch: " + item["path"])
    pending = {}
    states = set()
    for f in plan["files"]:
        path = root / f["path"]
        raw = path.read_bytes() if path.exists() else None
        norm, newline = normalized(raw)
        h = digest(norm) if norm is not None else None
        if h == f["after"]:
            states.add("applied")
            continue
        if h != f["before"]:
            raise RuntimeError("Source preimage mismatch: " + f["path"])
        states.add("original")
        lines = (norm or b"").decode("utf-8").splitlines(keepends=True)
        for hunk in reversed(f["hunks"]):
            offset = hunk["offset"]
            if lines[offset:offset+len(hunk["old"])] != hunk["old"]:
                raise RuntimeError("Exact hunk mismatch: " + f["path"])
            lines[offset:offset+len(hunk["old"])] = hunk["new"]
        post = "".join(lines).encode("utf-8")
        if digest(post) != f["after"]:
            raise RuntimeError("Postimage mismatch: " + f["path"])
        pending[path] = (raw, post.replace(b"\n", newline))
    if len(states) != 1:
        raise RuntimeError("Partially applied motion patch")
    return pending

def write(path, raw):
    fd, tmp = tempfile.mkstemp(dir=path.parent, prefix=".geo7-motion-")
    try:
        with os.fdopen(fd, "wb") as f:
            f.write(raw)
        os.replace(tmp, path)
    finally:
        if os.path.exists(tmp):
            os.unlink(tmp)

def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("engine", type=Path)
    parser.add_argument("--check", action="store_true")
    parser.add_argument("--backup", type=Path)
    args = parser.parse_args()
    root = args.engine.resolve()
    plan = json.loads(PLAN.read_text(encoding="utf-8"))
    head = subprocess.check_output(["git","-C",str(root),"rev-parse","HEAD"], text=True).strip()
    if head != plan["engine_head"]:
        raise RuntimeError("Unexpected Godot engine source revision")
    pending = preflight(root,plan)
    print(f"DOM8C RAW MOTION PATCH CHECK PASS files={len(plan['files'])} state={'original' if pending else 'applied'}")
    if args.check or not pending:
        return
    if args.backup is None or args.backup.exists():
        raise RuntimeError("New backup directory required")
    args.backup.mkdir(parents=True)
    for path,(raw,_) in pending.items():
        if raw is not None:
            backup = args.backup / path.relative_to(root)
            backup.parent.mkdir(parents=True,exist_ok=True)
            backup.write_bytes(raw)
    (args.backup/"plan.json").write_bytes(PLAN.read_bytes())
    written = []
    try:
        for path,(raw,post) in pending.items():
            write(path,post)
            written.append((path,raw))
        if preflight(root,plan):
            raise RuntimeError("Postimage verification failed")
    except BaseException:
        for path,raw in reversed(written):
            if raw is None:
                path.unlink()
            else:
                write(path,raw)
        raise
    print("DOM8C RAW MOTION PATCH APPLIED",len(pending))

if __name__ == "__main__":
    main()
