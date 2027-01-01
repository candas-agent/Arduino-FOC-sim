#!/usr/bin/env python3
"""What docs/stable.md promises is still there: options, exit codes, verdicts.json, names of the tests, inputs of the workflows. Plays a few
short tests (1 min).

    python3 selftest/test_stable.py [--lib dev]
"""
import argparse
import json
import os
import re
import subprocess
import sys
import tempfile

import yaml

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, os.path.join(ROOT, "suite"))
import verdicts  # noqa: E402

SUITES = {"suite/run_suite.py": ("examples", "velocity_openloop/*"), "suite/targeted.py": ("targeted", "math/*"),
          "suite/phased.py": ("end-to-end", "phased/gimbal-openloop-3pwm-voltage-cascade-sine-perfect-none*")}
bad = []


def check(ok, what):
    print("   %s: %s" % ("PASS" if ok else "FAIL", what))
    if not ok:
        bad.append(what)


def load(*path):
    with open(os.path.join(ROOT, *path), encoding="utf-8") as f:
        return yaml.safe_load(f)


def program(name, *args):
    return subprocess.run([sys.executable, os.path.join(ROOT, name)] + list(args), capture_output=True, text=True, env=dict(os.environ, COLUMNS="500"))


def options(name):
    """{option: its values, None when free} from --help."""
    out = {}
    for m in re.finditer(r"^  (?:-\w, )?(--[\w-]+)(?: \[?\{([^}]*)\})?", program(name, "--help").stdout, re.M):
        out[m.group(1)] = m.group(2).split(",") if m.group(2) else None
    return out


def groups():
    now = {"examples": ["fuzz"], "targeted": list(load("tests", "targeted.yaml")["families"])}
    for f in ("examples", "calibration", "features"):
        now["examples"] += list(load("tests", f + ".yaml").get("examples") or {})
    return now


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--lib", default="dev")
    lib = ap.parse_args().lib
    s = load("tests", "stable.yaml")
    check(s["format"] == verdicts.FORMAT and s["verdicts"] == list(verdicts.VERDICTS), "verdicts.json: same format, same verdicts")
    for name, wanted in s["options"].items():
        have = options(name)
        gone = [o for o, values in wanted.items() if o not in have or not set(values or ()) <= set(have[o] or ())]
        check(not gone, "%s: its options%s" % (name, ", without " + ", ".join(gone) if gone else ""))
    for name, wanted in s["workflows"].items():
        w = load(".github", "workflows", name)
        have = {k: x.get("default") for k, x in w.get("on", w.get(True))["workflow_call"]["inputs"].items()}  # YAML reads `on` as true
        check(all(k in have and have[k] == v for k, v in wanted.items()), "%s: its inputs and their default values" % name)
    now = groups()
    for suite, names in s["groups"].items():
        gone = sorted(set(names) - set(now[suite]) - set(s["gone"]))
        check(not gone, "%s: names of the tests%s" % (suite, ", gone: " + ", ".join(gone) if gone else ""))
        new = sorted(set(now[suite]) - set(names))
        check(not new, "%s: the new tests are in tests/stable.yaml%s" % (suite, ", not " + ", ".join(new) if new else ""))

    with tempfile.TemporaryDirectory() as d:
        for name, (suite, tests) in SUITES.items():
            out = os.path.join(d, suite)
            r = program(name, "--lib", lib, "--filter", tests, "--out", out)
            path = os.path.join(out, "verdicts.json")
            if not os.path.exists(path):
                check(False, "%s writes verdicts.json\n%s%s" % (name, r.stdout[-500:], r.stderr[-1500:]))
                continue
            with open(path, encoding="utf-8") as f:
                v = json.load(f)
            check({"format", "suite", "build", "library", "counts", "tests"} <= set(v) and v["suite"] == suite and v["tests"]
                  and {"repo", "ref", "sha"} <= set(v["library"]) and list(v["counts"]) == sorted(verdicts.VERDICTS)
                  and all(t["verdict"] in verdicts.VERDICTS and isinstance(t["why"], str) for t in v["tests"].values())
                  and sum(v["counts"].values()) == len(v["tests"]), "%s: fields of verdicts.json, %d tests" % (name, len(v["tests"])))
            check(r.returncode == (1 if v["counts"]["fail"] else 0), "%s: exit code %d" % (name, r.returncode))
            r = program(name, "--lib", os.path.join(d, "nowhere"), "--filter", tests, "--out", out)
            check(r.returncode == 2 and not os.path.exists(path), "%s: a library that is not there, code 2 and no verdicts.json" % name)
            r = program(name, "--lib", lib, "--filter", "no_such_test/*", "--out", out)
            check(r.returncode == 2, "%s: no test of this name, code 2" % name)
    print("FAILED: %d" % len(bad) if bad else "all passed")
    return 1 if bad else 0


if __name__ == "__main__":
    sys.exit(main())
