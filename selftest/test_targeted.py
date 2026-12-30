#!/usr/bin/env python3
"""Tests of the targeted tests (suite/targeted.py): no unexpected failure on the library, the same results twice, and
a failure on each deliberately broken copy of mutants_targeted.yaml.

    python3 selftest/test_targeted.py [--lib dev]
"""
import argparse
import json
import os
import re
import shutil
import subprocess
import sys

import yaml

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(HERE)
sys.path.insert(0, os.path.join(ROOT, "suite"))
import library  # noqa: E402
import run_suite  # noqa: E402
import targeted  # noqa: E402


def play(lib, out, pattern="*", against="none", drivers=run_suite.DEFAULT_DRIVERS, show=False):
    r = subprocess.run([sys.executable, os.path.join(ROOT, "suite", "targeted.py"), "--lib", lib, "--out", out,
                        "--filter", pattern, "--against", against, "--drivers", drivers], capture_output=True, text=True)
    print("   " + (r.stdout.strip().splitlines() or [r.stderr[-300:]])[-1], flush=True)
    if show and r.returncode:
        for c in results(out):  # which one, readable in the log of GitHub
            if c[1] == "fail":
                print("      %s: %s" % (c[0], "; ".join("%s: %s" % (x[1], x[2]) for x in c[2] if not x[0])[:400]), flush=True)
    return r.returncode


def results(out):
    with open(os.path.join(out, "results.json")) as f:
        return [(c["id"], c["status"], c["checks"]) for c in json.load(f)["cases"]]


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--lib", default="dev")
    ap.add_argument("--out", default=os.path.join(ROOT, "out", "selftest-targeted"))
    a = ap.parse_args()
    lib = library.resolve(a.lib, os.path.join(ROOT, ".cache"))["path"]
    failures = []

    def check(ok, what):
        print("   %s: %s" % ("PASS" if ok else "FAIL", what), flush=True)
        if not ok:
            failures.append(what)

    one, two = os.path.join(a.out, "one"), os.path.join(a.out, "two")
    check(play(lib, one, show=True) == 0, "no unexpected failure on %s" % a.lib)
    # each column title of the report has its explanation in docs/targeted.md, and nothing there is left over
    with open(os.path.join(one, "report.md")) as f:
        lines = f.read().splitlines()
    titles = [x for line, below in zip(lines, lines[1:]) if below.startswith("|---") for x in line.strip("| ").split(" | ")]
    check(not [x for x in titles if x != "function" and "<a href=" not in x], "every column title explained in docs/targeted.md")
    linked = set(re.findall(r'docs/targeted\.md#([^"]+)"', "\n".join(lines)))
    left = sorted(x for x in targeted.doc_help() if "-" in x and x not in linked)
    check(not left, "every explained column in the report %s" % (left or ""))
    some = "*/gimbal/*,math/*"
    play(lib, two, some)
    again = results(two)
    ids = {x[0] for x in again}
    check([x for x in results(one) if x[0] in ids] == again, "identical results twice")
    with open(os.path.join(HERE, "mutants_targeted.yaml")) as f:
        mutants = yaml.safe_load(f)["mutants"]
    parts = {"foc": lib, "drivers": library.resolve(run_suite.DEFAULT_DRIVERS, os.path.join(ROOT, ".cache"))["path"]}
    for m in mutants:
        part = m.get("library", "foc")
        d = os.path.join(a.out, "lib-" + m["name"])
        shutil.rmtree(d, ignore_errors=True)
        shutil.copytree(parts[part], d, ignore=shutil.ignore_patterns(".git"))
        p = os.path.join(d, m["file"])
        with open(p) as f:
            src = f.read()
        if src.count(m["old"]) != 1:
            check(False, "%s: the text to change is not found once in %s (library changed?)" % (m["name"], m["file"]))
            continue
        with open(p, "w") as f:
            f.write(src.replace(m["old"], m["new"]))
        now = dict(parts, **{part: d})
        check(play(now["foc"], os.path.join(a.out, "mutant-" + m["name"]), m["filter"], drivers=now["drivers"]) == 1, "%s seen (%s)" % (m["name"], m["about"]))
    # the same broken copy compared with the library it comes from, then the other way round
    m = mutants[0]
    d, out = os.path.join(a.out, "lib-" + m["name"]), os.path.join(a.out, "compare")
    for tested, ref, arrow, what in ((d, lib, "✅→❌", "broken"), (lib, d, "❌→✅", "fixed")):
        play(tested, out, m["filter"], ref)
        with open(os.path.join(out, "report.md")) as f:
            check("| %s |" % arrow in f.read(), "comparison: %s shown as %s" % (what, arrow))
    print("\ntargeted self-tests: %s" % ("all passed" if not failures else "FAILED: " + ", ".join(failures)))
    return 1 if failures else 0


if __name__ == "__main__":
    sys.exit(main())
