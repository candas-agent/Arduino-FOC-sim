#!/usr/bin/env python3
"""Tests of the table of the pull requests (suite/upstream_prs.py) on made-up results: no network, no simulation."""
import fnmatch
import os
import re
import shutil
import sys
import tempfile
from types import SimpleNamespace

sys.path.insert(0, os.path.join(os.path.dirname(os.path.dirname(os.path.abspath(__file__))), "suite"))
import phased  # noqa: E402
import program_size  # noqa: E402
import pr_result  # noqa: E402
import pr_site  # noqa: E402
import targeted  # noqa: E402
import upstream_prs as up  # noqa: E402

os.environ.pop("GITHUB_RUN_ID", None)  # no request to GitHub from here: refused at random without a token (rate limit)
bad = []


def check(ok, what):
    print("   %s: %s" % ("PASS" if ok else "FAIL", what))
    if not ok:
        bad.append(what)


def pr(n, files, merge="clean"):
    suites = up.suites_for(files, True)
    return {"pr": n, "title": "change | %d" % n, "author": "someone", "draft": False, "head": "b" * 40, "url": "u%d" % n,
            "merge": merge, "conflicts": files if merge == "conflict" else [], "files": files, "suites": suites,
            "checks": "pass", "key": "k%d" % n, "lib": "simplefoc/Arduino-FOC@dev+x"}


def main():
    check(up.suites_for(["src/BLDCMotor.cpp"], True) == ["examples", "targeted", "phased", "low_side"], "about the current: low-side sense too")
    check(up.suites_for(["src/sensors/HallSensor.cpp"], True) == ["examples", "targeted", "phased"], "library code: three suites")
    check(up.suites_for(["src/BLDCMotor.cpp"], False) == ["examples", "targeted"], "without the end-to-end suite")
    check(up.suites_for(["src/drivers/hardware_specific/stm32/stm32_mcu.cpp"], False) == ["targeted", "stm32"], "STM32 driver: targeted, and end-to-end on simulated STM32")
    cs = "src/current_sense/hardware_specific/stm32/"
    check([up.boards_for(x) for x in ([cs + "stm32g4/stm32g4_hal.cpp"], [cs + "stm32f1/a.cpp", cs + "stm32f4/a.h"], [cs + "stm32_mcu.cpp"],
                                      [cs + "stm32_mcu.cpp", cs + "stm32h7/a.cpp"], [cs + "b_g431/a.cpp"], ["src/BLDCMotor.cpp"],
                                      ["src/current_sense/LowsideCurrentSense.cpp"], ["src/drivers/StepperDriver2PWM.cpp"], ["src/sensors/MagneticSensorI2C.cpp"])]
          == ["g431", "f103,f446", "shared", "shared,h723", "esc1", ""] + 3 * ["shared,espressif"], "STM32 end-to-end: on the families that change, a few on each for what they share")
    check(up.long_options({"boards": "g431"}, "stm32") == ["--stm32", "g431"] and up.long_options({}, "low_side") == ["--low-side"], "options of each long suite")
    check(up.suites_for(["README.md", "src/drivers/hardware_specific/rp2040/x.cpp"], True) == [], "RP2040, documentation: none")
    esp32 = ["src/current_sense/hardware_specific/esp32/esp32_mcu.cpp"]
    check(up.suites_for(esp32, True) == ["targeted", "stm32"] and up.filter_of({"files": esp32}, "targeted") == "esp32_*" and up.boards_for(esp32) == "espressif",
          "ESP32 current sense: its targeted tests, and end-to-end on simulated ESP32")
    atmega = ["src/drivers/hardware_specific/atmega/atmega328_mcu.cpp"]
    check(up.suites_for(atmega, True) == ["targeted"] and up.filter_of({"files": atmega}, "targeted") == "avr_*", "driver of the Arduino Uno: its targeted tests")
    utils = ["examples/utils/calibration/find_kv_rating/encoder/find_kv_rating/find_kv_rating.ino"]
    check(up.suites_for(utils, True) == ["targeted"] and up.filter_of({"files": utils}, "targeted") == "utility_examples/*", "utility example: its targeted tests")

    check(up.checks_text({"n": 3, "fail": ["a", "b"]}, {"a"}) == "**1 of 3 fail**: b" and
          "not only here" in up.checks_text({"n": 3, "fail": ["a"]}, {"a"}), "library checks: a failure seen elsewhere too is told apart")

    d = tempfile.mkdtemp()
    ref = {f: up.reference(f + ".json")["scenarios"] for f in ("dev", "phased", "low_side", "stm32")}
    inline = {i for i in ref["phased"] if "~from" not in i}
    low = {i for i in ref["low_side"] if "~from" not in i}
    check(low <= inline and up.reference("low_side.json")["library"]["sha"] == up.reference("phased.json")["library"]["sha"],
          "low-side reference: same runs and same library as the end-to-end one (docs/phased.md, --low-side)")
    spec = phased.load("phased.yaml")
    motors = phased.load("motors.yaml")["motors"]
    variants = phased.load("variants.yaml")["variants"]
    cs = phased.combos(spec, motors, variants)
    special = phased.combos(spec, motors, variants, special=True)
    names = ["%s/%s" % (c["group"], phased.tag_of(c)) for c in special]
    check(len(set(names)) == len(names) and set(names) == {i for i in up.reference("special.json")["scenarios"] if "~from" not in i},
          "phased.py --special: every run is in its reference")
    r = {"_measured": {"0 charac measured R": 1.4}}  # model 1: dev is 40 % too high
    worse = [phased.worse_than_dev([{"name": "0 charac measured R", "value": x, "limit": 1.0, "ok": abs(x - 1) <= 0.2, "phase": "0 charac"}], r)
             for x in (1.0, 1.2, 1.45, 1.55, 0.5)]
    check([len(x) for x in worse] == [0, 0, 0, 1, 1], "characterisation: only a value further from the model than on dev is a regression")
    ids = {w: ["%s/%s" % (c["group"], phased.tag_of(c)) for c in phased.on_stm32(spec, cs, w, motors, variants)] for w in ("all", "shared", "f446", "esc1", "espressif")}
    check(set(ids["shared"]) <= set(ids["all"]) and all(len(set(x)) == len(x) for x in ids.values())
          and {i.split("/")[0] for i in ids["shared"]} == set(phased.BOARDS + ["esc1"])
          and set(ids["f446"]) == {i for i in ids["all"] if i.startswith("f446/")} and set(ids["esc1"]) == {i for i in ids["all"] if i.startswith("esc1/")},
          "STM32 end-to-end: a few runs on every board when the code is common, all those of the board for its own")
    check(all(phased.on_six(c, motors, c["board"]) for c in phased.on_stm32(spec, cs, "all", motors, variants) if "six" in c), "6PWM runs: none that its dead time makes impossible")
    check({i for i in ref["stm32"] if "~from" not in i} == set(ids["all"] + ids["espressif"])
          and up.reference("stm32.json")["library"]["sha"] == up.reference("phased.json")["library"]["sha"],
          "STM32 reference: every run of tests/phased.yaml (stm32) on every board and (espressif), same library as the end-to-end one")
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
    check(up.by_chance({"_failed": ["a"], "_unstable": {"a": 3, "b": 1}}) and not up.by_chance({"_failed": ["a", "c"], "_unstable": {"a": 3}})
          and not up.by_chance({"_failed": ["a"]}) and not up.by_chance({}), "examples: a failure of dev that comes and goes is told apart")
    lucky = next(i for i, v in ref["dev"].items() if v["_status"] == "fail" and up.by_chance(v))
    up.write(os.path.join(d, "pr-8", "examples", "results.json"), {
        "meta": {"library": {}}, "verdicts": {lucky: {"status": "pass", "checks": []}}, "results": {lucky: {"measures": {}}}})
    check(not up.result_examples(os.path.join(d, "pr-8"))["fixes"], "examples: one that dev fails now and then is not fixed")
    arm, other = "angle_openloop/gimbal/half", "mxlemming_hub/velocity@sense_errors"  # both pass in the reference
    gone = {"status": "pass", "checks": [], "note": "known bug not reproduced: fixed?"}
    up.write(os.path.join(d, "pr-7", "examples", "results.json"), {
        "meta": {"library": {}, "build": "stm32"}, "verdicts": {arm: gone, other: gone},
        "results": {arm: {"measures": {}}, other: {"measures": {}}}})
    r7 = up.result_examples(os.path.join(d, "pr-7"))
    kept = {"status": "pass", "checks": [], "same": True}
    up.write(os.path.join(d, "pr-11", "examples", "results.json"), {"meta": {"library": {}, "build": "stm32"}, "verdicts": {
        arm: kept, other: kept, lucky: dict(kept, status="dev fails too")}, "results": {i: {"measures": {}} for i in (arm, other, lucky)}})
    r11 = up.result_examples(os.path.join(d, "pr-11"))
    check((r11["same"], r11["breaks"], r11["fixes"], r11["changed"]) == (3, {}, {}, 0) and "3 of the 3 tests were not played" in up.overview(
        pr(11, ["src/BLDCMotor.cpp"]), "a" * 40, {"examples": r11}), "examples: those with the program of dev are not played, and said so")
    check(list(r7["fixes"]) == [arm] and r7["compared"] == 1, "examples: a bug that only shows on ARM is seen as fixed")
    moved = {"status": "fail", "checks": [{"name": "p1 iq ripple_pp", "kind": "reference", "value": 2.0, "ref": 1.0, "limit": 1.1, "ok": False}]}
    both = dict(moved, checks=moved["checks"] + [{"name": "p1 iq mean", "kind": "limit", "value": 2.0, "limit": 1.0, "ok": False}])
    names = [i for i, v in ref["dev"].items() if v["_status"] == "pass"][:up.FEW + 2]

    def aside(n, d=os.path.join(d, "pr-12")):
        """n examples with a measure alone further from dev, and one over a limit."""
        up.write(os.path.join(d, "examples", "results.json"), {
            "meta": {"library": {}}, "verdicts": {i: moved if k < n else both for k, i in enumerate(names[:n + 1])},
            "results": {i: {"measures": {}} for i in names[:n + 1]}})
        return up.set_aside({"examples": up.result_examples(d)})["examples"]
    few, many = aside(up.FEW), aside(up.FEW + 1)
    check(len(few["remarks"]) == up.FEW and list(few["breaks"]) == [names[up.FEW]], "examples: a few measures that move are remarks, a limit is not")
    check("remarks" not in many and len(many["breaks"]) == up.FEW + 2, "examples: many measures that move are a real effect")
    few["breaks"] = {}
    check(up.verdict(pr(12, ["src/BLDCMotor.cpp"]), {"examples": few}) != "breaks" and up.REMARKS in up.overview(
        pr(12, ["src/BLDCMotor.cpp"]), "a" * 40, {"examples": few}), "a pull request with remarks only breaks nothing, and the report lists them")
    runs = [i for i, v in ref["phased"].items() if v["_status"] == "pass"][:2]
    up.write(os.path.join(d, "pr-1", "phased", "summary.json"), {
        runs[0]: {"status": "fail", "phases": {}, "stopped_by": "prologue", "first_fail": "prologue", "init": {"index": "fail"}},
        runs[1]: {"status": "pass", "phases": {}}, runs[1] + "~from3": {"status": "fail", "phases": {}}})
    p = up.result_phased(os.path.join(d, "pr-1"))
    check(p["n"] == 2 and [x["group"][:15] for x in p["breaks"].values()] == ["start-up, index"], "end-to-end: named after the step that fails")
    both = [i for i, v in ref["low_side"].items() if v["_status"] == "pass"][:2]
    stop = {"status": "fail", "phases": {}, "stopped_by": "3 velocity", "first_fail": "3 velocity"}
    up.write(os.path.join(d, "pr-10", "low_side", "summary.json"), {i: stop for i in both})
    w = up.result_phased(os.path.join(d, "pr-10"), suite="low_side")
    text = up.overview(pr(10, ["src/BLDCMotor.cpp"]), "a" * 40, {"phased": dict(w, breaks={both[0]: w["breaks"][both[0]]}), "low_side": w})
    check(list(w["breaks"]) == both and "1 of the 2 low-side runs that break do not" in text and "docs/tests/low_side.md" in text,
          "low-side: what only this sense shows is told apart")
    dead = next(i for i, v in ref["phased"].items() if "~from" not in i and v["_status"] == "known bug" and
                "pass" not in [x for k, x in v["_phases"].items() if k != "prologue"])
    up.write(os.path.join(d, "pr-6", "phased", "summary.json"), {
        dead: {"status": "fail", "phases": {}, "stopped_by": "prologue", "first_fail": "prologue", "init": {"current": "fail"}}})
    q = up.result_phased(os.path.join(d, "pr-6"))
    check(list(q["differs"]) == [dead] and not q["breaks"], "end-to-end: a run where nothing worked on dev is not broken by the change")
    gain = {"name": "gain", "ok": False, "phase": "1 tune", "detail": "2, expected 1"}
    v = {"stopped_by": "1 tune", "checks": [{"name": "trace", "ok": False, "phase": "prologue", "detail": "x"}, gain, dict(gain, name="b")]}
    check(phased.why(v) == "gain: 2, expected 1 +1 more" and phased.why({"checks": [dict(gain, ok=True)]}) == "",
          "end-to-end: the reason is what was measured in the phase that failed")

    case = {"known": None, "messages": [], "t": 1}
    no = [[False, "initFOC", "returned 0"]]
    up.write(os.path.join(d, "pr-6", "targeted", "results.json"), {"cases": [
        dict(case, id="read_i2c/AS5600", status="fail", checks=no, dev_failed=[]),
        dict(case, id="read_i2c/MT6701", status="fail", checks=no, dev_failed=["angle"])]})
    t = up.result_targeted(os.path.join(d, "pr-6"))
    check(list(t["breaks"]) == ["read_i2c/AS5600"] and list(t["differs"]) == ["read_i2c/MT6701"], "targeted: what dev fails too is apart")
    check(up.verdict(pr(6, ["src/BLDCMotor.cpp"]), {"targeted": dict(t, breaks={}), "examples": t, "phased": q, "low_side": dict(q)}) == "breaks" and
          up.verdict(dict(pr(6, []), suites=["targeted"]), {"targeted": dict(t, breaks={})}) == "differs", "verdict: fails differently")
    names = {"targeted": {"n": 0, "breaks": {}, "fixes": {}, "errors": ["sketches/targeted_stm32/targeted_stm32.ino:83: error: x"]}}
    check(up.verdict(dict(pr(6, []), suites=["targeted"]), names) == "not testable", "a test sketch that does not compile says nothing on the change")

    up.write(os.path.join(d, "pr-8", "targeted", "results.json"), {"cases": [
        dict(case, id="extremes/angles", status="known bug", checks=no, dev_failed=["_atan2", "initFOC"], broken=[], repaired=["_atan2"]),
        dict(case, id="math/park", status="fail", checks=no + [[False, "q", "2"]], dev_failed=["initFOC"], broken=["q"], repaired=[])]})
    t = up.result_targeted(os.path.join(d, "pr-8"))
    check(list(t["fixes"]) == ["extremes/angles"] and t["breaks"]["math/park"]["why"].startswith("q: 2"),
          "targeted: one of several bugs fixed, a new failure in a group that already fails on dev")
    c = {"dev": [[True, "a", ""], [False, "b", ""]], "checks": [[False, "a", ""], [True, "b", ""], [False, "c", ""]]}
    check(targeted.changed_checks(c, {}) == {"broken": ["a"], "repaired": ["b"]} and
          targeted.changed_checks(c, {"columns": "current"})["broken"] == [], "targeted: the checks that change")
    up.write(os.path.join(d, "pr-8", "phased", "summary.json"), {
        dead: {"status": "known bug", "phases": {}, "repaired": ["4 angle"]}, runs[0]: {"status": "pass", "phases": {}, "repaired": []}})
    check(up.result_phased(os.path.join(d, "pr-8"))["fixes"][dead]["why"] == "a part of it: angle", "end-to-end: one of two bugs fixed")
    check(up.suites_for(["examples/motion_control/x.ino", "src/drivers/hardware_specific/stm32/stm32_mcu.cpp"], True) == ["examples", "targeted", "stm32"],
          "an example and an STM32 driver: both")

    # dev is newer than the stored reference: what it breaks by itself is not in the report of a pull request
    p9 = dict(pr(9, ["src/BLDCMotor.cpp"]), suites=["examples"])
    for n in (0, 9):
        up.write(os.path.join(d, "pr-%d" % n, "examples", "results.json"), {
            "meta": {"library": {}}, "verdicts": {ok[0]: {"status": "pass", "checks": []}, ok[1]: fail},
            "results": {ok[0]: {"measures": {"p": {"values": {"x": 1.0}}}}, ok[1]: {"measures": {}}}})
    up.write(os.path.join(d, "plan.json"), {"prs": [dict(p9, pr=0), p9]})
    up.replays = lambda: {}
    up.make_report(SimpleNamespace(out=d), p9, "a" * 40)
    r9 = up.read(os.path.join(d, "pr-9", "result.json"))["examples"]
    check(not r9["breaks"] and r9["changed"] == 0, "report: what dev breaks by itself is not counted")
    for n in (0, 9):
        shutil.rmtree(os.path.join(d, "pr-%d" % n))

    base = {"breaks": {ok[1]: {}}, "fixes": {}}
    check(not up.without_dev(dict(r), base)["breaks"], "what dev breaks by itself is not counted")

    prs = [pr(1, ["src/BLDCMotor.cpp"]), pr(2, ["README.md"]), pr(3, ["src/BLDCMotor.cpp"], "conflict"), pr(4, ["src/BLDCMotor.cpp"])]
    prs.append(dict(pr(5, ["src/BLDCMotor.cpp"]), kept={"key": "k5", "verdict": "same", "breaks": "", "fixes": "", "date": "2026-01-01",
                                                      "errors": [], "report": "old", "played": ["examples"], "merge": "clean"}))
    up.write(os.path.join(d, "pr-1", "result.json"), {"examples": r, "phased": p, "targeted": {"n": 1, "breaks": {}, "fixes": {}, "errors": []},
                                                          "low_side": {"n": 1, "breaks": {}, "fixes": {}, "errors": []}})
    args = SimpleNamespace(out=d, state=os.path.join(d, "state.json"))
    up.replays = lambda: {1: "https://x/pr/1/"}
    up.notes = lambda: {"causes": {1: {"head": "b" * 10, "short": "a sign", "text": ["The sign is lost."], "checked": "yes."},
                                   4: {"head": "c" * 10, "short": "old cause", "text": ["Old."], "checked": "yes."}}, "known_checks": {}}
    up.make_table(args, {"repo": "a/b", "dev": "a" * 40, "prs": prs})
    got = {x["pr"]: x["verdict"] for x in up.read(os.path.join(d, "summary.json"))["rows"]}
    check(got == {1: "breaks", 2: "not testable", 3: "conflict", 4: "error", 5: "same"}, "one result per pull request: %s" % got)
    check(set(up.read(args.state)) == {"1", "2", "3"}, "one without a result is played again next time")
    rows = [x for x in open(os.path.join(d, "summary.md")).read().splitlines() if x.startswith("| [#")]
    check(len({x.count("|") for x in rows}) == 1, "a title with | keeps the table in one piece")
    check(re.sub(r"\]\(\S+?\)|\[", "", rows[0]).endswith("| **1** example<br>**1** end-to-end | **1** example | a sign |"), "the table has the numbers only")
    page = open(os.path.join(d, "summary.md")).read()
    check("| a sign |" in rows[0] and "old cause" not in page and page.count("▶ replay") == 1, "a cause only for the commit it was written for, a replay only if there is one")
    text = up.overview(prs[0], "a" * 40, {"examples": r})
    noted = up.with_notes(text, prs[0], up.replays())
    check(noted.index("## Likely cause") < noted.index(up.BREAKS) and "Written by an AI" in noted and "pr/1/" in noted
          and up.with_notes(text, dict(prs[0], head="d" * 40), {}) == text, "report: cause and replay added apart from the results")

    site = os.path.join(d, "site")
    up.write(os.path.join(d, "pr-1", "overview.md"), up.overview(dict(prs[0], title="[x](javascript:1) <b>"), "a" * 40, {"examples": r}))
    up.write(os.path.join(d, "plan.json"), {"all": True})
    pr_site.update(d, site, up.replays())
    web = open(os.path.join(site, "index.html")).read()
    one = open(os.path.join(site, "reports", "1", "index.html")).read()
    check('href="reports/1/"' in web and "a sign" in web and "Likely cause" in one and "javascript:" not in one and "<b>" not in one, "web pages: table and report")
    summ = up.read(os.path.join(d, "summary.json"))
    up.write(os.path.join(d, "summary.json"), dict(summ, rows=[dict(x, head="d" * 40) for x in summ["rows"] if x["pr"] == 1]))
    up.write(os.path.join(d, "plan.json"), {"all": False})
    left = pr_site.update(d, site, {})["rows"]
    web = open(os.path.join(site, "index.html")).read()
    check(len(left) == 5 and "a sign" not in web and "Likely cause</h2>" not in open(os.path.join(site, "reports", "1", "index.html")).read(),
          "web pages: a run on one pull request keeps the others, a cause goes when the commit changes")
    up.write(os.path.join(d, "plan.json"), {"all": True})
    check(len(pr_site.update(d, site, {})["rows"]) == 1, "web pages: closed pull requests are removed")
    before = open(os.path.join(site, "reports", "1", "report.md")).read()
    up.write(os.path.join(d, "summary.json"), dict(summ, rows=[dict(x, verdict="error") for x in summ["rows"] if x["pr"] == 1]))
    up.write(os.path.join(d, "pr-1", "overview.md"), "# no result")
    left = pr_site.update(d, site, {})["rows"]
    check(left[0]["verdict"] == "breaks" and open(os.path.join(site, "reports", "1", "report.md")).read() == before,
          "web pages: a run without result keeps the last result and its report")
    check('href="bugs/"' in web and os.path.exists(os.path.join(site, "bugs", "index.html")), "web pages: the known bugs, linked from the table")
    one = {"severity": "minor", "what": "w", "seen": "here"}
    api, up.api = up.api, lambda path: {"merged_at": "x" if path.endswith("/8") else None, "state": "closed"}
    text = pr_site.bugs_text({"checked": "today", "bugs": [dict(one, title="A"), dict(one, title="B", prs=[7]), dict(one, title="C", prs=[8]),
                                                          dict(one, title="D", prs=["drivers#9"]), dict(one, title="E", prs=[8], part="p")]}, "a/b", {7})
    up.api = api
    check("**2 not reported**" not in text and "**1 not reported**" in text and "1 with a fix" in text and "](../reports/7/)" in text
          and text.index("### C") > text.index("Fixed in dev (1)") > text.index("### E") and "a/b-drivers/pull/9" in text,
          "known bugs: not reported, fix proposed, fixed when the pull request is merged")
    check("<img" not in pr_site.web("![x](https://x/y.png)", "t", "report"), "web pages: no picture in a title")
    kept = [(prs[0], dict(up.read(args.state)["1"], breaks="**148 examples**: velocity_encoder 52, ...<br>**126 targeted**: x 44"))]
    check("**148** [examples](" in up.table_text("a/b", "a" * 40, kept) and "velocity_encoder" not in up.table_text("a/b", "a" * 40, kept), "a result kept from an older version: numbers only")
    page += up.overview(prs[0], "a" * 40, {"examples": r})
    check("| Failed tests | Failing test |" in page and "| Fixed tests | Fixed test |" in page, "a number says what it counts")
    check("| Pull request | Result | Breaks | Fixes |" in page and "docs/phased.md)" in page, "a suite links to its description")
    groups = [("examples", i.split("/")[0]) for i in ref["dev"]] + [("phased", "velocity (hall)"), ("low_side", "torque (hall)"), ("stm32", "velocity (encoder)"), ("phased", "start-up, index (encoder)")]
    with open(os.path.join(up.ROOT, "tests", "phased.yaml")) as f:  # what is fixed is grouped by sensor
        y = up.yaml.safe_load(f)
        groups += [("phased", k) for a in [y["axes"]] + y["added_values"] for k in a.get("sensor", [])]
    with open(os.path.join(up.ROOT, "tests", "targeted.yaml")) as f:
        groups += [("targeted", x.get("title", k)) for k, x in up.yaml.safe_load(f)["families"].items()]
    lost = {g for g in groups if not up.described(*g)}
    lost |= {g for g in groups if up.described(*g) and not os.path.exists(os.path.join(up.ROOT, up.described(*g)))}
    check(not lost, "every group of tests has a description: %s" % (sorted(lost) or "yes"))
    check(up.narrow("a limit_voltage_vector") == "a limit_\u200bvoltage_\u200bvector", "long names can be cut on a phone")
    check("does not compile the files it changes" in up.overview(prs[1], "a" * 40, {}), "a report also without tests")

    # the drivers library: its own tests, table and reports
    f = up.driver_filters
    check(f(["src/encoders/stm32hwencoder/STM32HWEncoder.cpp"], True) == {"targeted": "stm32_sensors/*,stm32_sensors_more/*,stm32_sensors_m0/*"}, "drivers: the tests of the changed folder only")
    check(list(f(["src/encoders/smoothing/SmoothingSensor.h"], True)) == ["examples", "targeted", "phased", "low_side"] and
          list(f(["src/encoders/smoothing/SmoothingSensor.h"], False)) == ["examples", "targeted"], "drivers: SmoothingSensor, the four suites")
    check(not f(["src/encoders/tle5012b/STM32TLE5012B.cpp", "src/encoders/smoothing/README.md"], True), "drivers: no test, or documentation only")
    used = {s: [i for i in list(ref[{"examples": "dev"}.get(s, s)]) for g in gs if fnmatch.fnmatch(i, g)] for s in ("examples", "phased", "low_side")
            for gs in [[g for x in up.driver_tests()[s].values() for g in x]]}
    check(all(used.values()), "drivers: the filters match runs of the references: %s" % {s: len(x) for s, x in used.items()})
    with open(os.path.join(up.ROOT, "suite", "phased.py")) as g:
        src = g.read()
    check(all('["%s"] if sensor == "%s"' % (x, s) in src for s, x in up.DRIVER_SENSORS.items()), "drivers: the same sensors as in phased.py")
    lib = "simplefoc/Arduino-FOC-drivers@" + "a" * 40
    pd = dict(pr(1, []), url="https://github.com/simplefoc/Arduino-FOC-drivers/pull/1", lib="simplefoc/Arduino-FOC@" + "e" * 40,
              drivers=lib + "+" + "b" * 40, suites=["targeted"], filter={"targeted": "stm32_sensors/*"})
    check(up.with_drivers(pd) == {"drivers": pd["drivers"], "against_drivers": lib} and not up.with_drivers(prs[0]), "drivers: compared with their own dev")
    up.notes = lambda: {"causes": {1: {"head": "b" * 10, "short": "a sign", "text": ["The sign is lost."], "checked": "yes."}}, "known_checks": {}}
    good = {"targeted": {"n": 3, "breaks": {}, "fixes": {}, "errors": []}}
    text = up.overview(pd, "a" * 40, good)
    check(up.cause(pd) is None and "--repo simplefoc/Arduino-FOC-drivers" in text and "e" * 10 in text, "drivers: number 1 is not number 1 of the library")
    old = os.path.join(d, "old-site")
    shutil.copytree(site, old)
    e = os.path.join(d, "drivers-out")
    up.write(os.path.join(e, "pr-1", "result.json"), good)
    up.write(os.path.join(e, "pr-1", "overview.md"), text)
    up.write(os.path.join(e, "plan.json"), {"all": True})
    up.make_table(SimpleNamespace(out=e, state=args.state), {"repo": "simplefoc/Arduino-FOC-drivers", "dev": "a" * 40, "prs": [pd]})
    check({"1", "drivers#1"} <= set(up.read(args.state)), "drivers: kept results apart from those of the library")
    pr_site.update(e, site, {1: "https://x/pr/1/"})
    web = open(os.path.join(site, "index.html")).read()
    own = open(os.path.join(site, "drivers", "index.html")).read()
    check('href="drivers/"' in web and 'href="../"' in own and 'href="reports/1/"' in own and "pr/1/" not in own and "stm32hwencoder" in own,
          "drivers: a table of its own, linked with the other one")
    check(open(os.path.join(site, "reports", "table.json")).read() == open(os.path.join(old, "reports", "table.json")).read(), "drivers: the table of the library stays")
    text = pr_site.bugs_text({"checked": "today", "bugs": [dict(one, title="D", prs=["drivers#1"])]}, "simplefoc/Arduino-FOC", {"drivers#1"})
    check("](../drivers/reports/1/)" in text, "known bugs: link to the report of a pull request of the drivers library")

    # the size of the programs (suite/program_size.py)
    old = {"f103": {"open_loop": {"flash": 1000, "ram": 10}, "encoder": {"flash": 2000, "ram": 20}},
           "uno": {"open_loop": {"flash": 32000, "ram": 10}, "encoder": {"flash": 40000, "ram": 20}, "stepper": {"flash": 900, "ram": 9}}}
    new = {"f103": {"open_loop": {"flash": 1000, "ram": 10}, "encoder": {"flash": 1900, "ram": 24}},
           "uno": {"open_loop": {"flash": 32300, "ram": 10}, "encoder": {"flash": 40300, "ram": 20}, "stepper": {"why": "x.cpp: `error`"}}}
    v = program_size.verdict(new, old)
    check(program_size.say(v) == ["F103 -100 to +0", "Uno +300, 1 no longer fits, 1 does not compile"] and not program_size.same(v) and
          program_size.same(program_size.verdict(old, old)) and program_size.say(program_size.verdict(old, old)) == ["F103 same", "Uno same"], "size: %s" % program_size.say(v))
    gone = {b: {p: {"why": "no compiler"} for p in x} for b, x in old.items()}
    check(program_size.say(program_size.verdict(gone, gone)) == ["F103 not measured", "Uno not measured"], "size: nothing measured is not the same size")
    t1 = dict(prs[0], size={"new": new, "old": old, "verdict": v})
    text = up.overview(t1, "a" * 40, {"examples": r})
    check("## Size of the programs" in text and "| F103 | encoder, speed | 1900 | **-100** | 24 | **+4** |" in text and "32300 **(too big)** | **+300**" in text and
          "Uno, stepper, I2C sensor: `x.cpp: 'error'`" in text, "size: a table in the report")
    row = up.read(args.state)["1"]
    text = up.table_text("a/b", "a" * 40, [(t1, dict(row, size=v)), (prs[1], row)])
    rows = [x for x in text.splitlines() if x.startswith("| [#")]
    check("| Flash |" in text and "| F103 -100 to +0<br>Uno +300, 1 no longer fits" in rows[0] and len({x.count("|") for x in rows}) == 1 and
          "| Flash |" not in up.table_text("a/b", "a" * 40, [(prs[0], row)]), "size: a column of the table, only when it was measured")

    # the short result, for the check and the comment of library-pr.yml
    p1 = dict(pr(1, ["src/BLDCMotor.cpp"]), lib="a/fork@dev+b", size=t1["size"])
    f = os.path.join(d, "short.json")
    up.write(f, up.short(p1, {"examples": r, "targeted": {"n": 3, "breaks": {}, "fixes": {}, "errors": []}, "phased": q, "low_side": q}))
    s = pr_result.load(f)
    text = pr_result.comment(s, "https://x/run", "c" * 40)
    check(s["verdict"] == "breaks" and pr_result.headline(s)[1].startswith("1 test that passes on dev fails") and
          "Uno +300, 1 no longer fits" in text and "**Breaks:** [`%s`](" % ok[1].split("/")[0] in text and "https://x/run" in text, "short result: what breaks, with its page")
    x = {"n": 9, "breaks": {"velocity (hall)": 2}, "fixes": {}}
    up.write(f, {"verdict": "breaks", "errors": 0, "suites": {"phased": x, "low_side": x}})
    check(pr_result.comment(pr_result.load(f), "R", "c" * 40).count("velocity (hall)") == 1, "short result: one line for the same tests of two suites")
    up.write(f, {"verdict": "@all", "errors": "x", "size": {"f103": {"least": "@bad", "most": 1}, "uno": {}}, "suites": {"examples": {"n": "[x](y)", "breaks": {
        "@simplefoc": 2, "www.bad.com` <b>": 3, "x](http://bad)": 1, "a": "many"}, "fixes": ["@x"]}, "@other": {}}})
    text = pr_result.comment(pr_result.load(f), "R", "c" * 40)
    check(not any(x in text for x in ("@", "bad", "<b>", "http://", "many")) and "no result" in text, "short result: nothing copied from a forged file")
    check(not up.home(p1) and up.home(dict(p1, lib="simplefoc/Arduino-FOC@dev+b")) and "--repo a/fork" in up.overview(p1, "a" * 40, {"examples": r}),
          "a fork: neither the causes nor the replays of simplefoc/Arduino-FOC")
    print("pull request table: %s" % ("FAILED" if bad else "all passed"))
    return 1 if bad else 0


if __name__ == "__main__":
    sys.exit(main())
