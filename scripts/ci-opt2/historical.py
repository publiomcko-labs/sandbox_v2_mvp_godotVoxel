"""Authenticate historical RF-FIX0 artifacts without repeating tests."""
import hashlib, io, json, subprocess, zipfile
from pathlib import Path
REPO="publiomcko-labs/sandbox_v2_mvp_godotVoxel"
PINS=[
(49262792324,151560779736,16739358257,"b63c2fdea3f65a2a6e1628c9f57e26bcdabc7caac3b962ac182b36f32799d4ff","068bb5d55dd29fe7489de0c6dfa09ffe4ada1714","success"),
(49262792324,151560779234,16739831222,"45db0e89c7a2777bbdc558a47560fa7f6114b9ff0de8a97f254be947bada5fc9","068bb5d55dd29fe7489de0c6dfa09ffe4ada1714","failure"),
(49264375803,151566190567,16740086284,"969300cef0c1be4fc512d9838276cba0a7091bce4362b183e6340a486ff3e19b","8c02fa62ecb46b6a9968b5225a2d4a1c1e88d512","success"),
(49264375803,151566189844,16738483446,"fc3658d3559a31252bd9a3e03d1d1b5d83e618d2f4b48ecbf58796db98276382","8c02fa62ecb46b6a9968b5225a2d4a1c1e88d512","success")]
def require(c,m):
    if not c:raise RuntimeError(m)
def gh(s):return subprocess.check_output(["gh","api","repos/"+REPO+"/"+s],timeout=90)
def api(s):return json.loads(gh(s))
def main():
    evidence=[]
    for run,job,artifact,digest,sha,conclusion in PINS:
        r=api(f"actions/runs/{run}");j=api(f"actions/jobs/{job}");a=api(f"actions/artifacts/{artifact}")
        require(r["head_sha"]==sha and j["run_id"]==run and j["head_sha"]==sha and j["conclusion"]==conclusion and j["status"]=="completed","producer identity")
        require(a["workflow_run"]["id"]==run and a["digest"]=="sha256:"+digest and not a["expired"],"artifact metadata")
        raw=gh(f"actions/artifacts/{artifact}/zip");require(hashlib.sha256(raw).hexdigest()==digest,"artifact SHA256")
        with zipfile.ZipFile(io.BytesIO(raw)) as z:
            names=z.namelist();require(len(names)==len(set(names)) and z.testzip() is None,"ZIP ambiguity/CRC")
            if artifact==16739358257:
                require(b"RF_FIX0_FOCAL_PASS" in z.read("test_rf_fix0.txt"),"focal marker")
                for t in ("test_g21_r7_adaptive_emission","test_rpl2_basins","test_g21_relay"):
                    require(t+".txt" in names and bool(z.read(t+".txt").strip()),"missing individual historical receipt "+t)
            if artifact==16739831222:
                require(b"RF_FIX0_FOCAL_PASS" in z.read("test_rf_fix0.txt") and not z.read("test_g21_r7_adaptive_emission.txt").strip(),"known GCC failure not preserved")
            evidence.append({"run":run,"job":job,"artifact":artifact,"digest":digest,"sha":sha,"conclusion":conclusion,
                             "members":names,"status":"HISTORICAL_AUTHENTICATED_NOT_GENERIC_REUSE"})
        print("CI_OPT2_HISTORICAL_AUTH",artifact,conclusion,flush=True)
    Path("evidence-ci-opt2/historical.json").write_text(json.dumps(evidence,indent=2)+"\n")
if __name__=="__main__":main()
