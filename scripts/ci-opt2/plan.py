"""CI-OPT-2 shadow planner. No plan disposition is a test PASS."""
import argparse
import os
import hashlib
import json
import posixpath
import re
import subprocess
from pathlib import Path

HERE = Path(__file__).resolve().parent
INV = json.loads((HERE / "inventory.json").read_text())
SHA = re.compile(r"[0-9a-f]{40}\Z")
STD = set("""algorithm array atomic bit bitset cassert cctype cerrno cfenv cfloat charconv chrono cinttypes climits clocale cmath compare complex concepts condition_variable coroutine csetjmp csignal cstdarg cstddef cstdint cstdio cstdlib cstring ctime cwchar cwctype deque exception execution filesystem forward_list fstream functional future initializer_list iomanip ios iosfwd iostream istream iterator limits list map memory memory_resource mutex new numbers numeric optional ostream queue random ranges ratio regex scoped_allocator semaphore set shared_mutex source_location span sstream stack stdexcept stop_token streambuf string string_view system_error thread tuple type_traits typeindex typeinfo unordered_map unordered_set utility valarray variant vector version assert.h math.h stdint.h stdlib.h stdio.h string.h stddef.h""".split())
INC = re.compile(r'^\s*#\s*(include(?:_next)?|import)\s*(.*?)\s*$', re.M)
LITERAL = re.compile(r'(?:"([^"\n]+)"|<([^>\n]+)>)\s*(?://.*|/\*.*\*/\s*)?$')
def git(*args):
    return subprocess.check_output([os.environ.get("CI_OPT2_GIT","git"), *args])
def digest(value):
    return hashlib.sha256(json.dumps(value, sort_keys=True, separators=(",", ":")).encode()).hexdigest()
def source(test):
    return test if "/" in test else "tests/v3/" + test + ".cpp"

class Snapshot:
    def __init__(self, sha):
        if not SHA.fullmatch(sha):
            raise ValueError("exact SHA required")
        if git("rev-parse", sha + "^{commit}").decode().strip() != sha:
            raise ValueError("not an exact commit")
        self.sha = sha
        self.files = {}
        self.cache = {}
        for line in git("ls-tree", "-rz", sha).split(b"\0"):
            if not line:
                continue
            meta, name = line.split(b"\t", 1)
            mode, kind, oid = meta.decode().split()
            self.files[name.decode()] = (mode, kind, oid)
    def read(self, p):
        oid = self.files[p][2]
        if oid not in self.cache:
            self.cache[oid] = git("cat-file", "blob", oid).decode("utf-8")
        return self.cache[oid]
    def closure(self, root):
        known, unknown = {}, []
        todo = [root]
        while todo:
            p = todo.pop()
            if p in known:
                continue
            info = self.files.get(p)
            if not info or info[0] not in ("100644", "100755") or info[1] != "blob":
                unknown.append("missing/nonregular:" + p)
                continue
            known[p] = info[2]
            try:
                data = self.read(p)
            except (UnicodeError, subprocess.CalledProcessError):
                unknown.append("unreadable:" + p)
                continue
            # Translation phases: splice continuations, remove comments while preserving
            # literals; scan all branches, not just the current preprocessor configuration.
            data = re.sub(r"\\\r?\n", "", data)
            data = re.sub(r'/\*[\s\S]*?\*/|//[^\n]*|"(?:\\.|[^"\\])*"|\'(?:\\.|[^\'\\])*\'',
                          lambda m: (" " + "\n" * m.group().count("\n")) if m.group().startswith(("//","/*")) else m.group(), data)
            if re.search(r"__has_include|#\s*pragma\s+comment|%:\s*include|trigraph|#\s*embed\b|(?m:^[ \t]*(?:export\s+)?import\s)", data):
                unknown.append("dynamic dependency:" + p)
            for m in INC.finditer(data):
                match = LITERAL.fullmatch(m[2])
                if m[1] != "include" or not match:
                    unknown.append("nonliteral/include_next:" + p + ":" + m[2])
                    continue
                name = match[1] or match[2]
                candidates = ([posixpath.join(posixpath.dirname(p), name)] if match[1] else []) + [posixpath.join("native/src", name)]
                found = [x for x in dict.fromkeys(posixpath.normpath(x) for x in candidates) if x in self.files]
                if found:
                    todo.extend(found)
                elif match[1] or name not in STD:
                    unknown.append("unresolved:" + p + ":" + name)
        return known, sorted(set(unknown))

def workflow_contract(snapshot, path):
    # Only the exact legacy push trigger and commit-message condition are
    # orchestration metadata. All commands, flags, jobs and prerequisites remain bound.
    if path not in snapshot.files:
        return None
    data = snapshot.read(path)
    data = re.sub(r'(?m)^  push:\n(?:    [^\n]*\n|      [^\n]*\n)*', '', data)
    data = data.replace("    if: ${{ inputs.g21_campaign || github.event_name != 'push' || !contains(github.event.head_commit.message, '[g21-local-campaign]') }}\n", "")
    return hashlib.sha256(data.encode()).hexdigest()

def make_plan(base, head, checkpoint=False, approved_changes=()):
    a,b = Snapshot(base), Snapshot(head)
    if subprocess.run([os.environ.get("CI_OPT2_GIT","git"),"merge-base","--is-ancestor",base,head],capture_output=True).returncode:
        checkpoint = True
    changed = sorted(p for p in a.files.keys() | b.files.keys() if a.files.get(p) != b.files.get(p))
    focal_paths = {".github/workflows/"+p for p in INV["focal"]}
    focal_paths |= {p for v in INV["focal"].values() for p in v.get("scripts",[])}
    own = {".github/workflows/"+g["workflow"] for g in INV["groups"]}
    # Only explicitly identified reports and standalone C++ fixtures are irrelevant
    # absent an include edge. Unknown scripts, configuration, build/runtime changes
    # or workflow files require execution. No commit-message bypass.
    def classified(p):
        return (p.startswith("docs/") and p.endswith((".md",".json"))) or (
            p.startswith(("tests/v3/","tests/diagnostics/")) and p.endswith(".cpp")) or (
            p.startswith("native/src/") and p.endswith((".h",".hpp",".hh",".inl"))) or p in focal_paths or p in own
    unknown_changes = [p for p in changed if not classified(p) and p not in approved_changes]
    rows = []
    for g in INV["groups"]:
        for t in g["tests"]:
            p = source(t)
            da,ua = a.closure(p)
            db,ub = b.closure(p)
            wf = ".github/workflows/"+g["workflow"]
            delta = sorted(k for k in da.keys() | db.keys() if da.get(k)!=db.get(k))
            reasons = []
            if checkpoint: reasons.append("checkpoint/nonancestor")
            if unknown_changes: reasons.append("unclassified change")
            if ua or ub: reasons.append("uncertain transitive dependency")
            if delta: reasons.append("changed dependency")
            # Detect runtime file input conservatively, even when not represented by an include.
            # If any non-document/non-approved input changes, these cases cannot be excluded.
            runtime = [k for k in db if re.search(r"\b(?:ifstream|fstream|fopen|freopen|_wfopen|CreateFile[AW]?|read_file|load_file|filesystem|dlopen|LoadLibrary[AW]?)\b", re.sub(r"(?m)^\s*#\s*include[^\n]*", "", b.read(k)))]
            relevant_changes = [k for k in changed if not k.startswith("docs/") and k not in approved_changes and not (k in own and workflow_contract(a,k)==workflow_contract(b,k))]
            if runtime and relevant_changes: reasons.append("uncertain runtime dependency")
            ub = ub + (["runtime-input:"+k for k in runtime] if relevant_changes else [])
            if workflow_contract(a,wf) != workflow_contract(b,wf): reasons.append("workflow/flags/protocol changed")
            if wf not in a.files or wf not in b.files: reasons.append("workflow missing")
            identity = {"test":p,"compiler":g["compiler"],"flags":INV["flags"][g["compiler"]],
                        "dependencies":db,"workflow":workflow_contract(b,wf),"baselines":g.get("baselines",[]),
                        "protocol":g.get("protocol","compile and run; exit zero"),"schema":INV["schema"]}
            rows.append({"group":g["id"],"test":p,"disposition":"REQUIRED_EXECUTION" if reasons else "NOT_AFFECTED",
                         "reasons":reasons,"changed_dependencies":delta,"uncertain":sorted(set(ua+ub)),
                         "input_fingerprint":digest(identity),"identity":identity,
                         "qualification":"NOT_EVALUATED"})
    # Causal prerequisites remain required if downstream tests are required; no
    # historical PASS is fabricated. Exact matching executions can later be reused.
    if any(x["disposition"]=="REQUIRED_EXECUTION" and x["group"] in
           ("gcc","msvc","capacity-differential","integrated-differential","previous-support") for x in rows):
        for x in rows:
            if x["group"].startswith("causal-") and x["disposition"]=="NOT_AFFECTED":
                x["disposition"]="REQUIRED_EXECUTION"
                x["reasons"].append("causal prerequisite without authenticated receipt")
    return {"schema":1,"base":base,"head":head,"checkpoint":checkpoint,"changed":changed,
            "unknown_changes":unknown_changes,"cases":rows,
            "required":sum(x["disposition"]=="REQUIRED_EXECUTION" for x in rows),
            "known_failure":INV["known_failure"],"qualification":"NOT_EVALUATED"}
def main():
    p=argparse.ArgumentParser()
    p.add_argument("base");p.add_argument("head");p.add_argument("--checkpoint",action="store_true")
    p.add_argument("--out",required=True)
    args=p.parse_args()
    plan=make_plan(args.base,args.head,args.checkpoint)
    Path(args.out).write_text(json.dumps(plan,indent=2)+"\n")
    print("CI_OPT2_PLAN",len(plan["cases"]),plan["required"],plan["qualification"])
if __name__=="__main__":
    main()
