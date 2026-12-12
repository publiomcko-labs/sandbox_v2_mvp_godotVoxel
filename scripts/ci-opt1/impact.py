"""Conservative impact classification; labels never constitute a test PASS."""
import subprocess
import sys

def classify(paths):
    if not paths:
        return "NO_CHANGE_VERIFY_EXISTING_RECEIPTS"
    if all(p.startswith("docs/") or p in ("README.md",) for p in paths):
        return "DOCS_ONLY_NO_PHYSICAL_BUILD"
    if all(p == "scripts/ci-opt1/evidence.py" or p == ".github/workflows/g21-ci-opt1-evidence.yml" for p in paths):
        return "CHECKER_ONLY_REQUIRE_COMPATIBLE_ARCHIVE"
    if all(p.startswith("scripts/ci-opt1/") or p.startswith(".github/workflows/g21-ci-opt1-") for p in paths):
        return "INFRASTRUCTURE_QUALIFICATION_ONLY"
    return "ALL_AFFECTED_TESTS_REQUIRED"

if __name__ == "__main__":
    if sys.argv[1:] == ["--selftest"]:
        assert classify(["docs/x.md"]) == "DOCS_ONLY_NO_PHYSICAL_BUILD"
        assert classify(["scripts/ci-opt1/evidence.py"]) == "CHECKER_ONLY_REQUIRE_COMPATIBLE_ARCHIVE"
        assert classify(["native/src/fluids/shared.hpp"]) == "ALL_AFFECTED_TESTS_REQUIRED"
        assert classify(["unknown"]) == "ALL_AFFECTED_TESTS_REQUIRED"
        assert classify(["docs/x.md", "native/src/a.cpp"]) == "ALL_AFFECTED_TESTS_REQUIRED"
        print("CI_OPT1_IMPACT_SELFTEST_PASS")
    else:
        # Unknown/missing revision fails closed; include both sides of renames.
        raw = subprocess.check_output(["git", "diff", "--no-renames", "--name-only", "-z", sys.argv[1], sys.argv[2]])
        print(classify([p.decode() for p in raw.split(b"\0") if p]))
