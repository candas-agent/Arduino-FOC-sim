#!/usr/bin/env python3
"""Tests of the test tool itself.

  1. measures on known signals (test_measures.py)
  2. motor model against hand formulas (model_check.cpp)
  3. reproducibility: the quick series twice on the same library gives exactly the same measures
  4. bug injection: the quick series must fail on every broken library copy of mutants.yaml

    python3 selftest/run_selftests.py [--lib dev] [--skip-mutants]
"""
import argparse
import json
import os
import shutil
import subprocess
import sys
import tempfile

import yaml

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(HERE)
sys.path.insert(0, os.path.join(ROOT, "suite"))
import build  # noqa: E402
import library  # noqa: E402


def step(title):
    print("\n== " + title, flush=True)


def suite(lib, out, extra=()):
    cmd = [sys.executable, os.path.join(ROOT, "suite", "run_suite.py"), "--lib", lib, "--out", out, "--plots", "none"]
    r = subprocess.run(cmd + list(extra), capture_output=True, text=True)
    print("   " + (r.stdout.strip().splitlines() or ["(no output)"])[-1])
    return r.returncode


def measures_of(out):
    with open(os.path.join(out, "results.json")) as f:
        res = json.load(f)["results"]
    return {sid: a["measures"] for sid, a in res.items()}


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--lib", default="dev")
    ap.add_argument("--skip-mutants", action="store_true")
    ap.add_argument("--out", default=os.path.join(ROOT, "out", "selftest"))
    args = ap.parse_args()
    failures = []

    step("1. measures on known signals")
    if subprocess.run([sys.executable, os.path.join(HERE, "test_measures.py")]).returncode:
        failures.append("measures")

    step("2. motor model")
    exe = os.path.join(tempfile.mkdtemp(), "model_check")
    subprocess.run([build.CXX] + build.FLAGS + ["-I", os.path.join(ROOT, "sim", "model"),
                    os.path.join(HERE, "model_check.cpp"), os.path.join(ROOT, "sim", "model", "plant.cpp"),
                    os.path.join(ROOT, "sim", "model", "stepper.cpp"), "-o", exe],
                   check=True)
    if subprocess.run([exe]).returncode:
        failures.append("model")

    step("3. reproducibility (quick series twice)")
    lib = library.resolve(args.lib, os.path.join(ROOT, ".cache", "lib"))
    a, b = os.path.join(args.out, "repro1"), os.path.join(args.out, "repro2")
    rc = [suite(lib["path"], a, ["--no-reference"]), suite(lib["path"], b, ["--no-reference"])]
    if rc != [0, 0]:
        failures.append("quick series does not pass on %s" % args.lib)
    elif measures_of(a) != measures_of(b):
        failures.append("reproducibility")
        print("   FAIL: two runs gave different measures")
    else:
        print("   PASS: identical measures")

    if not args.skip_mutants:
        step("4. bug injection (the quick series must fail on each mutant)")
        with open(os.path.join(HERE, "mutants.yaml")) as f:
            mutants = yaml.safe_load(f)["mutants"]
        for m in mutants:
            d = os.path.join(args.out, "lib-" + m["name"])
            shutil.rmtree(d, ignore_errors=True)
            shutil.copytree(lib["path"], d)
            p = os.path.join(d, m["file"])
            with open(p) as f:
                src = f.read()
            if src.count(m["old"]) != 1:
                print("   %s: the text to change is not found once in %s (library changed?)" % (m["name"], m["file"]))
                failures.append("mutant %s not applied" % m["name"])
                continue
            with open(p, "w") as f:
                f.write(src.replace(m["old"], m["new"]))
            print(" - %s (%s):" % (m["name"], m["about"]))
            rc = suite(d, os.path.join(args.out, "mutant-" + m["name"]))
            if rc == 1:
                print("   PASS: the suite failed, as it must")
            else:
                print("   FAIL: the suite did not see this bug")
                failures.append("mutant %s not detected" % m["name"])

    print("\nself-tests: %s" % ("all passed" if not failures else "FAILED: " + ", ".join(failures)))
    return 1 if failures else 0


if __name__ == "__main__":
    sys.exit(main())
