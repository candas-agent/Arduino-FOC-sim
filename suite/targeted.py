#!/usr/bin/env python3
"""Targeted tests: many short independent cases, each on one calibration or calculation of the library.

    python3 suite/targeted.py                                # simplefoc/Arduino-FOC@dev, every case
    python3 suite/targeted.py --lib pull/123
    python3 suite/targeted.py --filter 'current_sense_*'     # some cases; --list to see them
See docs/targeted.md. Cases: tests/targeted.yaml. Report: out/targeted/report.md.
Exit code: 0 no unexpected failure, 1 at least one, 2 nothing could be run (build, filter).
"""
import argparse
import csv
import fnmatch
import itertools
import json
import math
import os
import re
import subprocess
import sys
import time
from concurrent.futures import ThreadPoolExecutor

import yaml

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import build  # noqa: E402
import library  # noqa: E402

ROOT = build.ROOT
SENSORS = {"magnetic": 0, "encoder": 1, "encoder_index": 2, "hall": 3, "I2C_AS5600": 4, "I2C_AS5048B": 4,
           "analog": 5, "PWM": 6, "PWM_pulseIn": 7}
GROUPS = {"clarke": 0, "park": 1, "modulation": 2, "pid": 3, "filter": 4,
          "angles": 10, "basic": 11, "extreme_modulation": 12, "bad_input": 13, "integers": 20,
          "hall": 30, "encoder": 31, "encoder_index": 32, "magnetic": 33,
          "outputs": 40, "phase_states": 41, "trapezoidal": 42, "timer_choice": 50, "timer_outputs": 51,
          "i2c": 60, "i2c_faults": 61, "i2c_bus": 62, "analog": 63, "pwm": 64, "pwm_faults": 65, "pwm_clock": 66}
MODULATIONS = {"SinePWM": 0, "SpaceVectorPWM": 1, "Trapezoid_120": 2, "Trapezoid_150": 3}
SIX_PWM_PINS = {"pin_ah": 5, "pin_al": 7, "pin_bh": 6, "pin_bl": 11, "pin_ch": 9, "pin_cl": 12}
# axes whose values are names for several simulator values (sim/magnetic.h)
CHOICES = {
    "chip": {"AS5600": {"i2c_chip": 1}, "AS5048B": {"i2c_chip": 2}, "MT6701": {"i2c_chip": 3}},
    "bus": {"free": {}, "blocked": {"i2c_sda_low": 9}, "for_good": {"i2c_sda_low": 1e6, "bus_result": 2},
            "clock_held": {"i2c_scl_low": 1, "bus_result": 1}},
    "output": {"usual": {}, "part": {"an_lo": 102, "an_hi": 921}, "noise": {"an_noise": 1.5}},
}
CS_PINS = (14, 15, 16)    # pins given to InlineCurrentSense, in its order
HALL_PINS = (2, 3, 4)     # pins given to HallSensor, in its order


def load(name):
    with open(os.path.join(ROOT, "tests", name)) as f:
        return yaml.safe_load(f)


def even(order):
    """True for ABC, BCA, CAB: the three wires keep their direction of rotation."""
    return order in ("ABC", "BCA", "CAB")


def wiring(v):
    """Simulator values of one case from its readable settings (see tests/targeted.yaml)."""
    v = dict(v)
    cfg = {"pin_en": 8}
    sensor = v.pop("sensor", 0)
    if str(sensor).startswith("I2C"):
        cfg["i2c_chip"] = 2 if sensor == "I2C_AS5048B" else 1
    sensor = SENSORS.get(sensor, sensor)
    wires, halls, rev = v.pop("wires", "ABC"), v.pop("halls", "ABC"), v.pop("reversed", 0)
    for leg, phase in zip("abc", wires):
        cfg["wire_" + leg] = "ABC".index(phase)
    cfg.update(sensor=sensor, sensor_rev=rev)
    # the direction a correct alignment finds (1 CW, -1 CCW) for the simulator's sensors, motor wired straight
    direction = 1 if sensor == 0 or sensor >= 4 else -1
    if not even(wires):
        direction = -direction
    if sensor == 3:
        for pin, h in zip(HALL_PINS, halls):
            cfg["pin_hall_" + h.lower()] = pin
        if not even(halls):
            direction = -direction
        # a hall sensor only gives the sector: the rest angle may be half a sector off
        cfg["angle_tol"] = math.pi / 6 + 0.15
    elif rev:
        direction = -direction
    if sensor in (1, 2):
        cfg.update(pin_enc_a=2, pin_enc_b=3, ppr=v.pop("ppr", 2048))
        if sensor == 2:
            cfg["pin_enc_i"] = 15
    if sensor == 5:
        cfg["pin_mag_analog"] = 15
    if sensor >= 6:
        cfg.update(pin_mag_pwm=2, mp_freq=919.5)  # not exactly the 920 Hz of the sketch, see known_bugs
    cfg["true_dir"] = direction
    order, signs = v.pop("cs_order", None), v.pop("cs_sign", None)
    slots = v.pop("cs_slots", "ABC"[:len(order)] if order else None)
    if order:
        for slot, leg, sign in zip(slots, order, signs):
            k = "ABC".index(slot)
            cfg["cs_pin_%d" % (k + 1)] = CS_PINS[k]
            cfg["pin_cs_" + leg.lower()] = CS_PINS[k]
            cfg["cs_inv_" + leg.lower()] = int(sign == "-")
    for axis, choices in CHOICES.items():
        if axis in v:
            v.update(choices[v.pop(axis)])
    if "dead_time" in v:  # 6PWM driver: dead time made by the timer (hardware) or by the code (software)
        cfg.update(SIX_PWM_PINS, six_pwm=1, six_pwm_software=int(v.pop("dead_time") == "software"))
    for k in ("modulation", "modulation_align"):
        if k in v:
            v[k] = MODULATIONS[v[k]]
    if "group" in v:
        v["group"] = GROUPS[v["group"]]
    cfg.update(v)
    if cfg.get("cs"):  # the sensor alignment is skipped with the true zero (magnetic sensor, motor wired straight)
        cfg["true_zero"] = (cfg["pp"] * 2 * math.pi * cfg.get("mag_offset", 0.1)) % (2 * math.pi)
    return cfg


def expand(spec):
    motors = load("motors.yaml")["motors"]
    cases = []
    for fam, f in spec["families"].items():
        for motor in f["motors"]:
            m = spec["motors"][motor]
            for values in itertools.product(*f["axes"].values()):
                axes = dict(zip(f["axes"], values))
                settings = dict(motors[m["model"]]["model"], **spec["settings"]["model"])
                settings.update(m["set"])
                settings.update(f.get("set") or {})
                settings.update(axes)
                tag = "_".join(str(x) if isinstance(x, str) else "%s%g" % (k, x) for k, x in axes.items())
                cid = "%s/%s" % (fam, tag) if f.get("sketch") else "%s/%s/%s" % (fam, motor, tag)
                cases.append({"id": cid, "family": fam, "motor": motor, "axes": axes, "cfg": wiring(settings),
                              "sketch": f.get("sketch", "targeted"), "arch": f.get("arch", "64")})
    return cases


def run_case(case, exe, out, timeout):
    """Plays one case. Adds status (pass, fail), checks [(ok, name, detail)] and the simulated time."""
    d = os.path.join(out, "runs", case["id"].replace("/", os.sep))
    os.makedirs(d, exist_ok=True)
    for f in ("serial.log", "events.csv", "info.txt"):  # nothing left of an earlier run
        if os.path.exists(os.path.join(d, f)):
            os.remove(os.path.join(d, f))
    cfg = os.path.join(d, "scenario.cfg")
    with open(cfg, "w") as f:
        f.write("# case %s (generated by suite/targeted.py)\n" % case["id"])
        for k, v in sorted(case["cfg"].items()):
            f.write("%s=%r\n" % (k, float(v)))
    checks, code = [], None
    if not os.path.exists(exe):
        with open(exe + ".error") as f:
            error = f.read()
        case.update(checks=[(False, "compiles", error)], status="fail", serial="", dir=d, messages=[])
        return case
    try:
        code = subprocess.run([exe, cfg, d], capture_output=True, timeout=timeout).returncode
    except subprocess.TimeoutExpired:
        checks.append((False, "run", "stopped after %g s of computing (endless loop?)" % timeout))
    log = ""
    if os.path.exists(os.path.join(d, "serial.log")):
        log = open(os.path.join(d, "serial.log"), errors="replace").read()
    checks += [(m[0] == "ok", m[1], m[2]) for m in re.findall(r"^CHECK (ok|FAIL) (.*?) \| (.*)$", log, re.M)]
    if os.path.exists(os.path.join(d, "events.csv")):
        with open(os.path.join(d, "events.csv")) as f:
            for e in csv.DictReader(f):
                checks.append((False, "monitor " + e["kind"], "%s: first at %.3f s, peak %s" % (
                    e["detail"], float(e["first"]), e["peak"])))
    # a run that ends without its last line and without a failed check: crash, or simulated time limit
    if code is not None and (code != 0 or ("DONE" not in log and all(c[0] for c in checks))):
        checks.append((False, "run", "ended early, exit code %s" % code))
    if not checks:
        checks.append((False, "run", "no check was made"))
    case.update(checks=checks, status="pass" if all(c[0] for c in checks) else "fail", serial=log, dir=d)
    case["messages"] = [ln for ln in log.splitlines() if re.search(r"CS: |MOT: ?(Err|Warn|Success)|rror", ln)
                        and not ln.startswith("CHECK")]
    info = os.path.join(d, "info.txt")
    if os.path.exists(info):
        with open(info) as f:
            case["t"] = float(dict(ln.strip().split("=") for ln in f if "=" in ln).get("t_end", 0))
    return case


def judge_known(c, known):
    """Known bugs (tests/targeted.yaml): every failed check must be a listed one, or the case is a failure."""
    c["known"] = None
    listed = [k for k in known if any(fnmatch.fnmatchcase(c["id"], p) for p in k["cases"])]
    if not listed:
        return
    failed = [n for ok, n, _ in c["checks"] if not ok]
    hit = [next((k for k in listed if fnmatch.fnmatchcase(n, k.get("check", "*"))), None) for n in failed]
    if not failed:
        if listed[0].get("passing") != "some":
            c.update(status="fixed", known=listed[0]["about"])
    elif None not in hit:
        c.update(status="known bug", known="; ".join(dict.fromkeys(k["about"] for k in hit)))


def first_failure(c):
    return "; ".join("%s: %s" % (n, d) for ok, n, d in c["checks"] if not ok)


def grid(cases, axes):
    """Table of one family and motor: last axis in columns, the others in rows. Only for two axes or more."""
    cols = list(axes[-1][1])
    mark = {"pass": "✓", "fail": "**✗**", "known bug": "(✗)", "fixed": "✓ (fixed)"}
    by = {tuple(c["axes"].values()): mark[c["status"]] for c in cases}
    out = ["| %s | %s |" % (" / ".join(a for a, _ in axes[:-1]), " | ".join("`%s`" % x for x in cols)),
           "|" + "---|" * (len(cols) + 1)]
    for row in itertools.product(*(v for _, v in axes[:-1])):
        cells = [by.get(row + (x,), "") for x in cols]
        if any(cells):
            out.append("| %s | %s |" % (" ".join(str(x) for x in row), " | ".join(cells)))
    return out


def report(cases, spec, lib, wall):
    n = {s: sum(c["status"] == s for c in cases) for s in ("pass", "fail", "known bug", "fixed")}
    head = "%d cases: %d passed, %d failed, %d known bugs" % (len(cases), n["pass"] + n["fixed"], n["fail"], n["known bug"])
    out = ["# Targeted tests", "", "Library %s (`%s`), %.0f s." % (lib["label"], lib["sha"], wall), "",
           "**%s**" % head, "", "| what is tested | motor | cases | passed | failed | known bugs |", "|---|---|---|---|---|---|"]
    groups = []
    for c in cases:
        if (c["family"], c["motor"]) not in groups:
            groups.append((c["family"], c["motor"]))
    for fam, motor in groups:
        cs = [c for c in cases if (c["family"], c["motor"]) == (fam, motor)]
        k = {s: sum(c["status"] == s for c in cs) for s in n}
        out.append("| %s (`%s`) | %s | %d | %d | %s | %d |" % (
            spec["families"][fam]["about"], fam, "-" if spec["families"][fam].get("sketch") else motor, len(cs),
            k["pass"] + k["fixed"], "**%d**" % k["fail"] if k["fail"] else "0", k["known bug"]))
    bad = [c for c in cases if c["status"] in ("fail", "known bug", "fixed")]
    if bad:
        out += ["", "## Where", "", "✓ right, **✗** wrong, (✗) wrong for a known reason. Only the groups with a wrong case."]
        for fam, motor in groups:
            axes = list(spec["families"][fam]["axes"].items())
            cs = [c for c in cases if (c["family"], c["motor"]) == (fam, motor)]
            if len(axes) > 1 and any(c in bad for c in cs):
                out += ["", "**%s, %s**" % (fam, motor), ""] + grid(cs, axes)
    for title, status in (("Failed", "fail"), ("Known bugs", "known bug"), ("Listed as known bugs, but they pass", "fixed")):
        sel = [c for c in cases if c["status"] == status]
        if not sel:
            continue
        out += ["", "## " + title, ""]
        if status != "fail":
            for about in dict.fromkeys(c["known"] for c in sel):
                same = [c for c in sel if c["known"] == about]
                out.append("- %s (%d cases, e.g. `%s`)" % (about, len(same), same[0]["id"]))
            continue
        for c in sel:
            out.append("- `%s`: %s" % (c["id"], first_failure(c)))
            if c["messages"]:
                out.append("  - the library said: %s" % "; ".join(m.strip() for m in c["messages"][:6]))
    notes = [(n, d[7:]) for c in cases for ok, n, d in c["checks"] if ok and d.startswith("noted: ")]
    if notes:
        out += ["", "## Noted", "", "What comes out for an input without a right answer; not a failure.", ""]
        out += ["- %s: %s" % n for n in notes]
    out += ["", "One case again: `python3 suite/targeted.py --lib %s --filter '<case>' -v`" % lib["label"], ""]
    return head, "\n".join(out)


def no_build(out, lib, err):
    """The library (or a test sketch with it) does not compile: no case can run, the report says so."""
    os.makedirs(out, exist_ok=True)
    print("does not compile, no case run:\n" + err)
    with open(os.path.join(out, "report.md"), "w") as f:
        f.write("# Targeted tests\n\nLibrary %s (`%s`)\n\n**Does not compile: no case was run.**\n\n```\n%s\n```\n" % (
            lib["label"], lib["sha"], err[:3000]))
    return 2


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--lib", default="dev", help="library to test (see suite/library.py): dev, pull/N, owner/repo@ref, a path")
    ap.add_argument("--filter", default="*", help="only the case ids matching this glob; several separated by commas")
    ap.add_argument("--list", action="store_true", help="list the cases and stop")
    ap.add_argument("--out", default=os.path.join(ROOT, "out", "targeted"))
    ap.add_argument("--jobs", type=int, default=os.cpu_count() or 2)
    ap.add_argument("--timeout", type=float, default=20, help="longest computing time of one case [s]")
    ap.add_argument("-v", action="store_true", help="print every check")
    a = ap.parse_args()
    spec = load("targeted.yaml")
    pats = a.filter.split(",")
    cases = [c for c in expand(spec) if any(fnmatch.fnmatchcase(c["id"], p) for p in pats)]
    if not cases:
        print("no case matches %r (--list shows them)" % a.filter)
        return 2
    if a.list:
        print("\n".join(c["id"] for c in cases))
        return 0
    t0 = time.time()
    lib = library.resolve(a.lib, os.path.join(ROOT, ".cache"))
    exes, errors, objs = {}, {}, {}
    for sk, arch in sorted({(c["sketch"], c["arch"]) for c in cases}):
        if arch not in objs:
            objs[arch] = build.build_library(lib["path"], os.path.join(ROOT, ".cache", "build-targeted"), a.jobs,
                                             reuse=lib["repo"] != "local", arch=arch)
        exes[sk] = os.path.join(a.out, "bin", sk)
        if os.path.exists(exes[sk]):
            os.remove(exes[sk])
        err = build.build_example(lib["path"], os.path.join(ROOT, "sketches", sk, sk + ".ino"), objs[arch][0], exes[sk], arch)
        if err:
            # a library file that does not compile is left out: its error is the cause, the link error only follows
            errors[sk] = "\n".join(e["text"] for e in objs[arch][1].values()) or "sketches/%s: %s" % (sk, err)
            with open(exes[sk] + ".error", "w") as f:
                f.write(build.build_error(errors[sk], lib["path"])["line"])
    if len(errors) == len(exes) or any(failed for arch, (_, failed) in objs.items() if arch != "32") and errors:
        return no_build(a.out, lib, next(iter(errors.values())))
    # one sketch alone that does not compile, or no 32 bit compiler on this computer: its cases fail, the others run
    t1 = time.time()
    with ThreadPoolExecutor(a.jobs) as ex:
        list(ex.map(lambda c: run_case(c, exes[c["sketch"]], a.out, a.timeout), cases))
    for c in cases:
        judge_known(c, spec.get("known_bugs") or [])
    head, text = report(cases, spec, lib, time.time() - t0)
    with open(os.path.join(a.out, "report.md"), "w") as f:
        f.write(text)
    with open(os.path.join(a.out, "results.json"), "w") as f:
        json.dump({"library": lib, "cases": [{k: c.get(k) for k in ("id", "status", "known", "checks", "messages", "t")}
                                             for c in cases]}, f, indent=1)
    for c in cases:
        if a.v:
            print("%s  %s" % (c["status"], c["id"]))
            for ok, name, detail in c["checks"]:
                print("    %s %s | %s" % ("ok  " if ok else "FAIL", name, detail))
            for m in c["messages"]:
                print("    > " + m.strip())
        elif c["status"] == "fail":
            print("  FAIL  %s: %s" % (c["id"], first_failure(c)))
    print("library %s, built in %.0f s, ran in %.0f s\n%s  ->  %s" % (
        lib["label"], t1 - t0, time.time() - t1, head, os.path.relpath(os.path.join(a.out, "report.md"))))
    return 1 if any(c["status"] == "fail" for c in cases) else 0


if __name__ == "__main__":
    sys.exit(main())
