"""What other programs can rely on (docs/stable.md): the file verdicts.json, the same for the three suites, and the exit codes.

verdicts.json:
  {"format": 1, "suite": "examples", "targeted" or "end-to-end", "library": {"repo", "ref", "sha"}, "build": "computer"...,
   "counts": {verdict: number of tests}, "tests": {name: {"verdict": one of VERDICTS, "why": "" or one line}}}
"""
import json
import os
import sys
import traceback

FORMAT = 1  # one more when a field or a verdict goes away or changes its meaning; a new field does not change it
VERDICTS = {
    "pass": "as it must be",
    "fixed": "passes, and fails on dev",
    "known bug": "fails because of a bug of dev that is already listed",
    "fails on dev too": "fails, as on dev: not a change",
    "fail": "fails: the version under test changed something, or does not compile"}
SAME = {"dev fails too": "fails on dev too", "informative": "fails on dev too"}  # names used inside the suites


def clear(out):
    """Before a run: the verdicts of an earlier one must not be taken for its own."""
    if os.path.exists(os.path.join(out, "verdicts.json")):
        os.remove(os.path.join(out, "verdicts.json"))


def write(out, suite, lib, build, tests):
    """tests: {name: (status in the suite, why)}."""
    tests = {name: {"verdict": SAME.get(status, status), "why": " ".join((why or "").split())[:300]} for name, (status, why) in tests.items()}
    unknown = {t["verdict"] for t in tests.values()} - set(VERDICTS)
    if unknown:
        raise ValueError("verdict without a meaning in verdicts.json: %s" % unknown)
    counts = {v: sum(t["verdict"] == v for t in tests.values()) for v in VERDICTS}
    with open(os.path.join(out, "verdicts.json"), "w", encoding="utf-8") as f:
        json.dump({"format": FORMAT, "suite": suite, "library": {k: lib.get(k, "") for k in ("repo", "ref", "sha")}, "build": build,
                   "counts": counts, "tests": tests}, f, indent=1, sort_keys=True)


def run(main):
    """Ends the program with the exit code of docs/stable.md: 0 nothing failed, 1 a test failed or the library does not compile,
    2 nothing could be played (wrong option, library not found, error of the simulator)."""
    try:
        code = main()
    except SystemExit as e:
        if not isinstance(e.code, str):
            raise
        print(e.code, file=sys.stderr)
        code = 2
    except Exception:  # an error of the simulator is not a failed test
        traceback.print_exc()
        code = 2
    sys.exit(code)
