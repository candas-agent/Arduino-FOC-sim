#!/usr/bin/env python3
"""Tests of the table of the pull requests (suite/upstream_prs.py) on made-up results: no network, no simulation."""
import os
import sys
import tempfile
from types import SimpleNamespace

sys.path.insert(0, os.path.join(os.path.dirname(os.path.dirname(os.path.abspath(__file__))), "suite"))
import upstream_prs as up  # noqa: E402

bad = []


def check(ok, what):
    print("   %s: %s" % ("PASS" if ok else "FAIL", what))
    if not ok:
        bad.append(what)


def pr(n, files, merge="clean"):
    suites = up.suites_for(files, True)
    return {"pr": n, "title": "change | %d" % n, "author": "someone", "draft": False, "head": "b" * 40, "url": "u%d" % n,
            "merge": merge, "conflicts": files if merge == "conflict" else [], "files": files, "suites": suites,
            "checks": "pass", "key": "k%d" % n, "lib": "x"}


def main():
    check(up.suites_for(["src/BLDCMotor.cpp"], True) == ["examples", "targeted", "phased"], "library code: three suites")
    check(up.suites_for(["src/BLDCMotor.cpp"], False) == ["examples", "targeted"], "without the end-to-end suite")
    check(up.suites_for(["src/drivers/hardware_specific/stm32/stm32_mcu.cpp"], True) == ["targeted"], "STM32 driver: targeted")
    check(up.suites_for(["README.md", "src/drivers/hardware_specific/esp32/x.cpp"], True) == [], "ESP32, documentation: none")

    check(up.checks_text({"n": 3, "fail": ["a", "b"]}, {"a"}) == "**1 of 3 fail**: b" and
          "not only here" in up.checks_text({"n": 3, "fail": ["a"]}, {"a"}), "library checks: a failure seen elsewhere too is told apart")

    d = tempfile.mkdtemp()
    ref = {f: up.reference(f + ".json")["scenarios"] for f in ("dev", "phased")}
    ok = [i for i, v in ref["dev"].items() if v["_status"] == "pass"][:2]
    known = next(i for i, v in ref["dev"].items() if v["_status"] == "known bug")
    same = {k: {"values": x} for k, x in ref["dev"][ok[0]].items() if not k.startswith("_")}
    fail = {"status": "fail", "checks": [{"name": "exit", "ok": False, "detail": "stopped"}]}
    up.write(os.path.join(d, "pr-1", "examples", "results.json"), {
        "meta": {"library": {}}, "verdicts": {ok[0]: {"status": "pass", "checks": []}, ok[1]: fail, known: {"status": "pass", "checks": []}},
        "results": {ok[0]: {"measures": same}, ok[1]: {"measures": {}}, known: {"measures": {}}}})
    r = up.result_examples(os.path.join(d, "pr-1"))
    check(list(r["breaks"]) == [ok[1]] and list(r["fixes"]) == [known], "examples: one broken, one fixed")
    check(r["changed"] == 2, "examples: the numbers equal to those of dev are recognised")
    runs = [i for i, v in ref["phased"].items() if v["_status"] == "pass"][:2]
    up.write(os.path.join(d, "pr-1", "phased", "summary.json"), {
        runs[0]: {"status": "fail", "phases": {}, "stopped_by": "prologue", "first_fail": "prologue", "init": {"index": "fail"}},
        runs[1]: {"status": "pass", "phases": {}}, runs[1] + "~from3": {"status": "fail", "phases": {}}})
    p = up.result_phased(os.path.join(d, "pr-1"))
    check(p["n"] == 2 and [x["group"][:15] for x in p["breaks"].values()] == ["start-up, index"], "end-to-end: named after the step that fails")
    base = {"breaks": {ok[1]: {}}, "fixes": {}}
    check(not up.without_dev(dict(r), base)["breaks"], "what dev breaks by itself is not counted")

    prs = [pr(1, ["src/BLDCMotor.cpp"]), pr(2, ["README.md"]), pr(3, ["src/BLDCMotor.cpp"], "conflict"), pr(4, ["src/BLDCMotor.cpp"])]
    prs.append(dict(pr(5, ["src/BLDCMotor.cpp"]), kept={"key": "k5", "verdict": "same", "breaks": "", "fixes": "", "date": "2026-01-01",
                                                      "errors": [], "report": "old", "played": ["examples"], "merge": "clean"}))
    up.write(os.path.join(d, "pr-1", "result.json"), {"examples": r, "phased": p, "targeted": {"n": 1, "breaks": {}, "fixes": {}, "errors": []}})
    args = SimpleNamespace(out=d, state=os.path.join(d, "state.json"))
    up.make_table(args, {"repo": "a/b", "dev": "a" * 40, "prs": prs})
    got = {x["pr"]: x["verdict"] for x in up.read(os.path.join(d, "summary.json"))["rows"]}
    check(got == {1: "breaks", 2: "not testable", 3: "conflict", 4: "error", 5: "same"}, "one result per pull request: %s" % got)
    check(set(up.read(args.state)) == {"1", "2", "3"}, "one without a result is played again next time")
    rows = [x for x in open(os.path.join(d, "summary.md")).read().splitlines() if x.startswith("| [#")]
    check(len({x.count("|") for x in rows}) == 1, "a title with | keeps the table in one piece")
    print("pull request table: %s" % ("FAILED" if bad else "all passed"))
    return 1 if bad else 0


if __name__ == "__main__":
    sys.exit(main())
