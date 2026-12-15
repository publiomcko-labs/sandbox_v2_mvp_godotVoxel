"""Authenticate raw checkout bytes against an exact Git blob, allowing CRLF/LF only."""
import hashlib,subprocess
from pathlib import Path
ROOT=Path(__file__).resolve().parents[2]
def req(ok,m):
    if not ok:raise RuntimeError(m)
def sha(x):return hashlib.sha256(x).hexdigest()
def blob_bytes(ref,path):
    return subprocess.check_output(["git","cat-file","blob",ref+":"+path],cwd=ROOT)
def blob_id(raw):
    return hashlib.sha1(b"blob "+str(len(raw)).encode()+b"\0"+raw).hexdigest()
def canonical(raw):
    x=raw.replace(b"\r\n",b"\n")
    req(b"\r" not in x,"bare CR in source")
    return x
def authenticate_source(raw,original,expected_raw_sha,expected_blob):
    req(sha(raw)==expected_raw_sha,"raw source SHA mismatch")
    req(blob_id(original)==expected_blob,"Git blob mismatch")
    req(canonical(raw)==canonical(original),"real source drift")
    return {"raw_sha256":sha(raw),"git_blob":expected_blob,"canonical_sha256":sha(canonical(raw)),"crlf_count":raw.count(b"\r\n"),"raw_equal_git_blob":raw==original}
def contracts():
    x=b"line1\nline2\n";y=x.replace(b"\n",b"\r\n")
    assert authenticate_source(y,x,sha(y),blob_id(x))["crlf_count"]==2
    assert authenticate_source(x,x,sha(x),blob_id(x))["raw_equal_git_blob"]
    for bad in (b"line1\rline2\n",b"line1 \nline2\n",b"\xef\xbb\xbf"+x,x+b"\n",x.replace(b"line1",b"line3")):
        try:authenticate_source(bad,x,sha(bad),blob_id(x))
        except RuntimeError:pass
        else:raise RuntimeError("source change accepted")
    try:authenticate_source(y,x,sha(x),blob_id(x))
    except RuntimeError:pass
    else:raise RuntimeError("raw hash substitution accepted")
