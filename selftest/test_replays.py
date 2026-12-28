#!/usr/bin/env python3
"""Tests of the replays (suite/replays.py): reading a report, the steps of a run, the page. Nothing is simulated."""
import os
import sys
import tempfile
from types import SimpleNamespace

sys.path.insert(0, os.path.join(os.path.dirname(os.path.dirname(os.path.abspath(__file__))), "suite"))
import replays  # noqa: E402
import upstream_prs as up  # noqa: E402

bad = []


def check(ok, what):
    print("%s  %s" % ("ok  " if ok else "FAIL", what))
    if not ok:
        bad.append(what)


def main():
    d = tempfile.mkdtemp()
    p = {"pr": 7, "title": "A <b> | title", "author": "x", "draft": False, "head": "b" * 40, "url": "https://x/pull/7", "conflicts": [],
         "merge": "clean", "files": ["src/BLDCMotor.cpp"], "suites": ["examples", "phased"], "checks": "?"}
    none = {"n": 5, "breaks": {}, "fixes": {}, "errors": [], "changed": 0, "compared": 5}
    res = {"examples": dict(none, breaks={"velocity_encoder/a": {"group": "velocity_encoder", "why": "w | 1"},
                                          "velocity_encoder/b": {"group": "velocity_encoder", "why": "w"}}),
           "phased": dict(none, fixes={"phased/hub-hall-x": {"group": "hall", "why": "failed on dev"}},
                          differs={"phased/hub-hall-y": {"group": "hall", "why": "other"}})}
    up.write(os.path.join(d, "pr-7", "overview.md"), up.overview(p, "a" * 40, res))
    r = replays.read_report(replays.find_report(d, 7))
    check([(t["suite"], t["group"], t["count"], t["id"], t["kind"]) for t in r["tests"]] == [
        ("examples", "velocity_encoder", 2, "velocity_encoder/a", "breaks"), ("end-to-end", "hall", 1, "phased/hub-hall-x", "fixes")],
        "the tests of a report as upstream_prs.py writes it: one per group, without those that fail on dev too")
    check((r["pr"], r["dev"], r["sha"]) == (7, "a" * 10, "b" * 10), "its commits")

    printed = [[0.5, "MOT:Enable driver."], [1.0, "MOT:Align sensor."], [1.02, "MOT:Index search..."], [3, "MOT:Ready."], [3.2, "MOT:x."]]
    sent = [[3.5, "MC1"], [3.5, "M2"], [6, "M0"], [7, "T1"], [7.1, "T2"], [7.2, "T3"]]
    check([s[1] for s in replays.steps(printed, sent, 3.0, None)] == [
        "start-up", "Enable driver", "Index search", "ready", "velocity mode, target 2", "target 0", "ramp to 3"], "the steps of a run")
    check(replays.steps(printed[:3], [], -1, None)[-1] == [1.0, "Index search"], "a start-up that never ends")
    check(replays.steps([], [[3.5, "target 1"]], 3.0, {"3 velocity": 0.5})[-1][1] == "velocity: target 1", "the phase of an end-to-end run")

    a = SimpleNamespace(pr=7, out=os.path.join(d, "rec"), site=os.path.join(d, "site"))
    os.makedirs(os.path.join(a.out, "7"))
    r["build"], r["tests"][1]["still"] = "stm32", True
    replays.call(os.path.join(a.out, "index.js"), "replays", [r])
    replays.call(os.path.join(a.out, "7", "0.js"), "replay", {"rate": 100, "dev": None, "pr": None})
    up.notes = lambda: {"causes": {7: {"head": "b" * 10, "short": "s", "text": ["t"], "checked": "c"}}}
    page = os.path.join(a.site, "pr", "7", "index.js")
    replays.make_page(a)
    r = replays.called(page)[0]
    check(r["cause"]["short"] == "s" and not r["report"], "the likely cause of this commit, no link to results that are not there")
    up.notes = lambda: {"causes": {7: {"head": "c" * 10, "short": "s", "text": ["t"], "checked": "c"}}}
    up.write(os.path.join(a.site, "reports", "7", "index.html"), "x")
    replays.make_page(a)
    r = replays.called(page)[0]
    check(r["cause"] is None and r["report"], "nothing when the cause is about another commit; the results")
    title = replays.called(os.path.join(a.site, "pr", "7", "index.js"))[0]["title"]
    check(title == "A <b> / title" and sorted(os.listdir(a.site)) == ["pr", "reports"], "the page has its title and stays in its folder")
    check(sorted(os.listdir(os.path.join(a.site, "pr", "7"))) == ["7", "index.html", "index.js"], "the page")
    with open(os.path.join(a.out, "7", "0.js"), "w") as f:
        f.write('replay({"rate": 1});alert(1);replay({})\n')
    try:
        replays.make_page(a)
        check(False, "code in a recorded file is refused")
    except ValueError:
        check(True, "code in a recorded file is refused")
    print("replays: %s" % ("FAILED" if bad else "all passed"))
    return 1 if bad else 0


if __name__ == "__main__":
    sys.exit(main())
