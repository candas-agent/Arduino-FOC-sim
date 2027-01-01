#!/usr/bin/env python3
"""Run the SimpleFOC example scenarios on the simulated board and motor, and say pass / fail.

    python3 suite/run_suite.py                       # simplefoc/Arduino-FOC@dev, quick series
    python3 suite/run_suite.py --lib pull/123 --series full
    python3 suite/run_suite.py --lib ../Arduino-FOC --against dev
See README.md for the options and for how a test passes.
"""
import argparse
import copy
import csv
import hashlib
import datetime
import fnmatch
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
import measures  # noqa: E402
import fuzz  # noqa: E402
import report  # noqa: E402
import share  # noqa: E402
import spread  # noqa: E402
import unchanged  # noqa: E402
import verdicts as public  # noqa: E402

ROOT = build.ROOT
TESTS = os.path.join(ROOT, "tests")
DEFAULT_REFERENCE = os.path.join(TESTS, "reference", "dev.json")
# Arduino-FOC-drivers commit used by the sketches that need it (SmoothingSensor, MXLEMMING observer): pinned, so the
# stored reference stays valid; --drivers to test another one
DEFAULT_DRIVERS = "simplefoc/Arduino-FOC-drivers@1f67e02e685118fff8442669157e21a4aee13b5c"

# measures where lower is better (compared with the reference as value <= ref * (1 + rel) + abs)
LOWER_IS_BETTER = ("abs_mean_error", "ripple_pp", "ripple_rms", "iq_rms", "overshoot_pct", "settling_time",
                   "zero_error", "rise_time", "bus_max")
# the current settles in a few ms: also recorded this finely [s] during this time after each command (fine.csv)
FINE = {"fine_dt": 2e-5, "fine_t": 0.05}


def load_yaml(name):
    with open(os.path.join(TESTS, name)) as f:
        return yaml.safe_load(f)


def merge(a, b):
    """Deep merge of dicts: b wins."""
    out = dict(a)
    for k, v in (b or {}).items():
        out[k] = merge(out[k], v) if isinstance(v, dict) and isinstance(out.get(k), dict) else v
    return out


# ------------------------------------------------------------------------------------------------ scenarios
def expand(examples, motors, spec):
    """Turns scenarios.yaml into a list of scenarios (dicts), sorted by id."""
    d = spec["defaults"]
    out = []

    def make(sid, ex_name, motor_name, series, steps, about, extra=None):
        ex = examples[ex_name]
        motor = motors[motor_name]
        s = merge(d, extra or {})
        s.update(id=sid, example=ex_name, motor=motor_name, series=series, about=about)
        cmd = ex["target"]["command"]
        qty = ex["target"]["quantity"]
        init = ex.get("initial", {})
        phases = [{"t": 0.0, "quantity": init.get("quantity", qty),
                   "target": None if init.get("target", 0) == "free" or ex["target"].get("relative")
                   else float(init.get("target", 0)), "label": "start"}]
        commands = []
        expects = []
        aligns = []
        last_v = float(init.get("target", 0)) if init.get("target", 0) != "free" else 0.0
        for st in steps:
            if isinstance(st, list):
                t, v = float(st[0]), st[1]
                commands.append((t, "%s%s" % (cmd, v)))
                ph = {"t": t, "quantity": qty, "target": float(v), "label": "%s%s" % (cmd, v)}
                if ex["target"].get("free"):  # the command is not a setpoint of the measured quantity
                    ph["target"] = None
                elif ex["target"].get("relative"):  # setpoint in another frame: measure the move from the last one
                    ph.update(target=None, delta=float(v) - last_v)
                last_v = float(v)
                phases.append(ph)
            elif "ramp_to" in st:
                t, v1, rate = float(st["t"]), float(st["ramp_to"]), float(st["rate"])
                v0 = next((p["target"] for p in reversed(phases) if p["quantity"] == qty and p["target"] is not None), 0.0)
                n = max(1, int(math.ceil(abs(v1 - v0) / rate / 0.05)))
                for k in range(1, n + 1):
                    commands.append((round(t + (k - 1) * 0.05, 6), "%s%.4g" % (cmd, v0 + (v1 - v0) * k / n)))
                phases.append({"t": t, "quantity": qty, "target": v1, "label": "ramp to %g" % v1,
                               "settle_from": round(t + (n - 1) * 0.05, 6)})
            else:
                t = float(st["t"])
                if "send" in st:
                    commands.append((t, st["send"]))
                    if "expect" in st:  # regular expression the sketch's reply to this command must match
                        expects.append((len(commands) - 1, st["send"], st["expect"]))
                    if "expect_range" in st:  # the last number of the reply must be within [low, high]
                        expects.append((len(commands) - 1, st["send"], tuple(float(x) for x in st["expect_range"])))
                    if st.get("check_alignment"):  # the sensor alignment printed in the reply vs the model
                        aligns.append((len(commands) - 1, st["send"]))
                if "sim" in st:  # a fault or supply change made by the simulator (sim/hal.cpp, applyFault)
                    commands.append((t, "!" + st["sim"]))
                if "quantity" in st:
                    tg = st.get("target", 0)
                    phases.append({"t": t, "quantity": st["quantity"], "target": None if tg == "free" else float(tg),
                                   "delta": st.get("delta"), "frame": st.get("frame"),
                                   "label": st.get("send", "") or st.get("sim", "") or st["quantity"]})
        s["commands"] = commands
        s["expects"] = expects
        s["aligns"] = aligns
        s["phases"] = phases
        s["tsim"] = max([p["t"] for p in phases] + [t for t, _ in commands]) + s["tail"]
        cfg = {}
        cfg.update(motor["model"])
        cfg.update(ex.get("model", {}))
        cfg.update(ex["wiring"])
        cfg.update({"loop_us": s["loop_us"], "pwm": s["pwm"], "tsim": s["tsim"], "rec_dt": s["rec_dt"],
                    "calc_us": round(s["loop_us"] * s["calc_part"], 1),
                    "mon_i_max": s["monitors"]["i_max"], "mon_i_t": s["monitors"]["i_t"],
                    "mon_w_max": s["monitors"]["w_max"]})
        if "i_max_setup" in s["monitors"]:
            cfg["mon_i_max_setup"] = s["monitors"]["i_max_setup"]
        if "vbus_max" in s["monitors"]:
            cfg["mon_vbus_max"] = s["monitors"]["vbus_max"]
        cfg.update(s.get("model", {}))
        s["cfg"] = cfg
        s["ino"] = [ex["path"]] + ex.get("old_paths", [])
        s["ino_root"] = "suite" if ex.get("source") == "suite" else "library"
        s["derive"] = ex.get("derive")  # other hardware for a library example (build.DERIVE), made at build time
        s["serial_ok"] = ex.get("serial_ok", [])
        s["arch"] = str(ex.get("arch", 64))
        s["defines"] = ex.get("defines", {})  # -D settings of a suite sketch (e.g. encoder resolution)
        s["drivers"] = ex.get("drivers", [])  # folders of Arduino-FOC-drivers/src the sketch needs
        out.append(s)

    def src_line(names, *needles):
        """(file, line) of the first line holding every needle, in the first of names that has one."""
        for name in names:
            with open(os.path.join(TESTS, name)) as f:
                for i, ln in enumerate(f, 1):
                    if all(n in ln for n in needles):
                        return "tests/" + name, i
        return "tests/" + names[0], 1

    def steps_text(steps, qty, cmd, unit=None):
        name = {"speed": "speed", "iq": "current", "angle": "angle"}[qty] if not unit else "voltage"
        unit = unit or {"speed": "rad/s", "iq": "A", "angle": "rad"}[qty]
        vals = []
        for st in steps:
            if isinstance(st, list):
                vals.append("%g" % st[1])
            elif "ramp_to" in st:
                vals.append("ramp %g" % st["ramp_to"])
        return "%s %s %s" % (name, ", ".join(vals), unit)

    for m in spec.get("matrix", []):
        for ex_name in m["examples"]:
            qty = examples[ex_name]["target"]["quantity"]
            for motor_name in m["motors"]:
                for prof_name in m["profiles"]:
                    prof = spec["profiles"][qty][prof_name]
                    over = m.get("series", {})
                    if prof_name in over:
                        series = over[prof_name]
                    else:
                        quick = prof.get("series") == "quick" and motors[motor_name].get("series") == "quick"
                        series = "quick" if quick else "full"
                    sid = "%s/%s/%s" % (ex_name, motor_name, prof_name)
                    make(sid, ex_name, motor_name, series, prof["steps"], prof.get("about", ""),
                         merge(prof.get("override") or {}, m.get("override")))
                    ex = examples[ex_name]
                    out[-1]["summary"] = "%s: %s" % (
                        ex.get("title", ex_name), steps_text(prof["steps"], qty, ex["target"]["command"],
                                                             ex["target"].get("unit")))
                    out[-1]["src"] = src_line([m.get("src_file", "scenarios.yaml")], "examples: [", ex_name, prof_name)
                    out[-1]["variants_all"] = m.get("variants", "all") == "all"
    def roundtrip_steps(rt):
        """Read, set, read back each parameter: the replies to the set and to the second read end with the new
        value (printed with 3 decimals). rt: {prefix: <motor letter>, t0, dt, set: {command: value}}."""
        steps, t = [], float(rt.get("t0", 0.0))
        dt = float(rt.get("dt", 0.02))
        for cmd, val in rt["set"].items():
            full = rt["prefix"] + cmd
            num = r"-?[0-9]+(\.[0-9]+)?\s*$"  # a value not set yet (phase resistance, kv...) reads 0
            want = r"(^|[^0-9.])%s\s*$" % re.escape("%.3f" % float(val))
            steps += [{"t": round(t, 6), "send": full, "expect": num},
                      {"t": round(t + dt, 6), "send": "%s%g" % (full, val), "expect": want},
                      {"t": round(t + 2 * dt, 6), "send": full, "expect": want}]
            t += 3 * dt
        return steps

    for sid, sc in (spec.get("scenarios") or {}).items():
        if sc.get("roundtrip"):
            sc = dict(sc, steps=roundtrip_steps(sc["roundtrip"]) + list(sc.get("steps") or []))
        make(sid, sc["example"], sc.get("motor", d["motor"]), sc.get("series", "full"), sc["steps"],
             sc.get("about", ""), sc.get("override"))
        out[-1]["known_bug"] = sc.get("known_bug")
        if sc.get("check_alignment_at_setup"):  # the alignment printed by initFOC() in setup() vs the model
            out[-1]["aligns"].insert(0, (None, "setup"))
        out[-1]["compare"] = sc.get("compare")
        out[-1]["summary"] = sc.get("summary") or re.split(r"(?<=\.)\s", (sc.get("about") or sid).strip())[0][:140]
        out[-1]["src"] = (src_line([sc.get("src_file", "fuzz.yaml")], *sc["src_needles"]) if sc.get("src_needles")
                          else src_line(["scenarios.yaml", "edge_cases.yaml", "calibration.yaml", "features.yaml"],
                                   "  %s:" % sid))
        out[-1]["variants_all"] = sc.get("variants") == "all"
        out[-1]["without"] = sc.get("without", [])  # variants it cannot run on
        if sc.get("measure") is False:  # replies only (expect steps): no motion phase is measured
            out[-1]["phases"] = []
    return sorted(out, key=lambda s: s["id"])


def apply_variants(scen, variants):
    """Copies of the scenarios for each imperfect variant (tests/variants.yaml): id <scenario>@<variant>, full
    series. The perfect variant keeps the plain id. Report rows: the scenario; columns: the variants."""
    out = []
    for s in scen:
        s["variant"] = "perfect"
        out.append(s)
        if not s.get("variants_all"):
            continue
        for vname, v in variants.items():
            if vname == "perfect" or vname in s.get("without", []) or (v.get("needs") and v["needs"] not in s["cfg"]):
                continue
            # "models": the motor models the variant applies to (three_phase, stepper; default both)
            if v.get("models") and ("stepper" if s["cfg"].get("stepper") else "three_phase") not in v["models"]:
                continue
            c = copy.deepcopy(s)
            c.update(id="%s@%s" % (s["id"], vname), variant=vname, series="full")
            c["cfg"].update(v.get("model", {}))
            for k, f in v.get("scale", {}).items():
                if k in c["cfg"] or k == "L":  # a value of another motor model (kv, kt) is left out
                    c["cfg"][k] = c["cfg"].get(k, {"L": 2e-3}.get(k, 0)) * f
            for k, val in v.get("settings", {}).items():
                c[k] = val
                c["cfg"][k] = val
            out.append(c)
    return sorted(out, key=lambda s: s["id"])


def write_cfg(s, path):
    with open(path, "w") as f:
        f.write("# scenario %s (generated by suite/run_suite.py)\n" % s["id"])
        fine = FINE if any(p["quantity"] == "iq" and p["target"] is not None for p in s["phases"]) else {}
        for k, v in sorted(dict(s["cfg"], **fine).items()):
            f.write("%s=%r\n" % (k, float(v)))
        for t, line in s["commands"]:
            f.write("@%r %s\n" % (t, line))


# ------------------------------------------------------------------------------------------------ analysis
def read_trace(path, t0):
    cols = {}
    with open(path) as f:
        r = csv.reader(f)
        head = next(r)
        for h in head:
            cols[h] = []
        for row in r:
            for h, v in zip(head, row):
                cols[h].append(float(v))
    cols["t"] = [t - t0 for t in cols["t"]]
    return cols


def current_step(m, fine, p, t1):
    """Rise and settling time of a current step from the fine record, when it is over before the end of this record."""
    seg = [(t, x) for t, x in zip(fine["t"], fine["iq"]) if p["t"] <= t < min(t1, p["t"] + FINE["fine_t"])]
    if not seg or p["target"] is None or p.get("settle_from") is not None:
        return {}
    t, x = zip(*seg)
    out = {}
    if m["settling_time"] < 0.9 * FINE["fine_t"]:
        exact = measures.last_entry(t, x, p["t"], p["target"], m["band"])
        if exact is not None:
            out["settling_time"] = exact
    if abs(p["target"] - x[0]) > m["band"]:
        rise = measures.rise_time(t, x, p["t"], p["target"])
        if rise is not None:
            out["rise_time"] = rise
    return out


def read_events(path):
    if not os.path.exists(path):
        return []
    with open(path) as f:
        return list(csv.DictReader(f))


STOPPED = {4: "frozen: an endless loop, simulated time no longer moves",
           5: "stuck: loop() does not return",
           6: "too slow: stopped by the real time limit"}


def stopped_at(s, info):
    """A run stopped before its end (STOPPED): (time after setup() [s] of the last sign of life, description), else
    None. The phase running at that time is the one to look at, the later ones were never played."""
    code = int(info.get("exit", 0))
    if code not in STOPPED:
        return None
    if info["t_setup"] < 0:
        return -1.0, "%s, in setup() at %.3f s" % (STOPPED[code], info["t_end"])
    t = (info["t_loop"] if code == 5 else info["t_end"]) - info["t_setup"]
    k = max((k for k, p in enumerate(s["phases"]) if p["t"] <= t), default=None)
    txt = "%s, at %.3f s of %g s" % (STOPPED[code], t, s["tsim"])
    if k is not None:
        txt += ", in phase p%d %s (%d of %d)" % (k, s["phases"][k]["label"], k + 1, len(s["phases"]))
    return t, txt


def analyse(s, run_dir):
    """Measures of one finished run. Returns dict(measures, health, info)."""
    info = {}
    with open(os.path.join(run_dir, "info.txt")) as f:
        for line in f:
            k, v = line.strip().split("=", 1)
            info[k] = float(v)
    serial = open(os.path.join(run_dir, "serial.log"), errors="replace").read()
    health = []
    events = read_events(os.path.join(run_dir, "events.csv"))
    sev = s["monitors"]["severity"]
    for e in events:
        level = sev.get(e["kind"], "warn")
        health.append({"name": "monitor " + e["kind"], "ok": level != "fail", "warn": level != "fail",
                       "detail": "%s: first at %.3f s, %s times, peak %s" % (e["detail"], float(e["first"]) - max(0, info["t_setup"]),
                                                                           e["count"], e["peak"])})
    stop = stopped_at(s, info)
    if stop:
        health.insert(0, {"name": "run", "ok": False, "detail": stop[1]})
        if info["t_setup"] < 0:
            return {"measures": {}, "health": health, "info": info, "events": events, "stopped": stop[0], "not_reached": []}
    elif info.get("exit", 0) != 0:
        health.append({"name": "run", "ok": False, "detail": "simulator exit code %d" % info["exit"]})
        return {"measures": {}, "health": health, "info": info, "events": events}
    setup_out = serial.split("[sim] setup() returned")[0]
    for line in s["serial_ok"]:
        if not re.search(line, setup_out):
            health.append({"name": "setup", "ok": False, "detail": "setup() did not print %r" % line})
    for pat in s["serial_fail"]:
        m = re.search(pat, serial)
        if m:
            ln = serial[serial.rfind("\n", 0, m.start()) + 1:serial.find("\n", m.end())]
            health.append({"name": "serial", "ok": False, "detail": "sketch printed %r" % ln.strip()})
    if s.get("expects"):
        # the reply to command k: the serial output between its "[sim t s] > ..." line and the next command line
        marks = list(re.finditer(r"\n\[sim [0-9.]+ s\] (?:> |simulator: |script: ).*\n", serial))
        for k, cmd, pat in s["expects"]:
            if k >= len(marks) and stop:
                continue
            if k >= len(marks):
                health.append({"name": "reply to %s" % cmd, "ok": False, "detail": "command not reached"})
                continue
            reply = serial[marks[k].end():marks[k + 1].start() if k + 1 < len(marks) else len(serial)]
            if isinstance(pat, tuple):
                nums = re.findall(r"-?[0-9]+(?:\.[0-9]+)?(?:[eE]-?[0-9]+)?", reply)
                ok = bool(nums) and pat[0] <= float(nums[-1]) <= pat[1]
                health.append({"name": "reply to %s" % cmd, "ok": ok, "detail": "%s %r (expected a value in [%g, %g])" % (
                    "got" if ok else "unexpected reply", reply.strip()[:120], pat[0], pat[1])})
                continue
            ok = re.search(pat, reply.strip()) is not None
            health.append({"name": "reply to %s" % cmd, "ok": ok, "detail": "%s %r (expected /%s/)" % (
                "got" if ok else "unexpected reply", reply.strip()[:120], pat)})
    align_out = {}
    if s.get("aligns"):
        marks = list(re.finditer(r"\n\[sim [0-9.]+ s\] (?:> |simulator: |script: ).*\n", serial))
        for k, cmd in s["aligns"]:
            if k is None:
                text = setup_out
            elif k < len(marks):
                text = serial[marks[k].end():marks[k + 1].start() if k + 1 < len(marks) else len(serial)]
            elif stop:
                continue
            else:
                health.append({"name": "alignment %s" % cmd, "ok": False, "detail": "command not reached"})
                continue
            truth = alignment_truth(s["cfg"])
            d = re.findall(r"sensor dir: (CCW|CW)", text)
            z = re.findall(r"Zero elec\. angle: (-?[0-9.]+)", text)
            ok = bool(d) and d[-1] == truth["direction"]
            health.append({"name": "alignment %s direction" % cmd, "ok": ok, "detail": "found %s, model %s (%s)" % (
                d[-1] if d else "nothing", truth["direction"], truth["about"])})
            if not z:
                health.append({"name": "alignment %s zero angle" % cmd, "ok": False, "detail": "no zero angle printed"})
                continue
            # error from the model value, or from the range of right values (encoder index: see alignment_truth)
            err = math.remainder(float(z[-1]) - truth["zero"], 2 * math.pi)
            w = truth.get("width", 0.0)
            err = 0.0 if -w <= err <= 0 else err + w if err < 0 else err
            align_out["align %s zero" % cmd] = {
                "quantity": "angle_el", "t0": None, "t1": None, "target": truth["zero"], "steady_from": None,
                "sensor": truth["sensor"], "values": {"zero_error": abs(err)},
                "detail": "found %s rad, model %s rad (%s)" % (
                    z[-1], "%.4f" % truth["zero"] if not truth.get("width") else "%.4f to %.4f" % (
                        (truth["zero"] - truth["width"]) % (2 * math.pi), truth["zero"]), truth["about"])}
    tr = read_trace(os.path.join(run_dir, "trace.csv"), info["t_setup"])
    t = tr["t"]
    fine = os.path.join(run_dir, "fine.csv")
    fine = read_trace(fine, info["t_setup"]) if os.path.exists(fine) else None
    # the bus voltage, when the scenario has a bus capacitor (docs/power.md); without one the supply is ideal
    bus = read_trace(os.path.join(run_dir, "power.csv"), info["t_setup"]) if s["cfg"].get("cbus", 0) > 0 else None
    series = {"speed": tr["w"], "iq": tr["iq"], "angle": tr["angle"], "id": tr.get("id")}
    if any(p.get("frame") == "sensor" for p in s["phases"]):
        # angle in the magnetic sensor's frame = the shaft angle a correct library reports: the sensor reading at
        # power-up (rotor angle + mag_offset turns, within one turn) plus the true rotation since
        a0 = tr["angle"][0]
        turns0 = a0 / (2 * math.pi) + s["cfg"].get("mag_offset", 0.1)
        off = 2 * math.pi * (turns0 - math.floor(turns0)) - a0
        series["sensor_angle"] = [a + off for a in tr["angle"]]
    st = s["settle"]
    out = {}
    phases = s["phases"]
    prev_mean = None
    not_reached = []  # phases a stopped run did not finish
    for k, p in enumerate(phases):
        t1 = phases[k + 1]["t"] if k + 1 < len(phases) else s["tsim"]
        if t1 - p["t"] < 1e-9:
            continue
        q = p["quantity"]
        if stop and t1 > stop[0]:
            not_reached.append("p%d %s %s" % (k, p["label"], q))
            continue
        before = phases[k - 1]["target"] if k and phases[k - 1]["quantity"] == q else None
        m = measures.phase_measures(t, series["sensor_angle" if p.get("frame") == "sensor" else q], p["t"], t1, p["target"], before, br.get(q, 0.0) if isinstance(br := st["band_rel"], dict) else br, st["band_abs"][q],
                                    st["hold"], settle_from=p.get("settle_from"))
        key = "p%d %s %s" % (k, p["label"], q)
        if not m["settled"]:
            health.append({"name": key, "ok": False, "detail": m["reason"]})
            prev_mean = None
            continue
        res = {"settling_time": m["settling_time"], "ripple_pp": m["ripple_pp"], "ripple_rms": m["ripple_rms"]}
        if p["target"] is None:
            res["mean"] = m["mean"]
        else:
            res["abs_mean_error"] = abs(m["mean_error"])
            if "overshoot_pct" in m:
                res["overshoot_pct"] = m["overshoot_pct"]
        if q == "iq" and fine:
            res.update(current_step(m, fine, p, t1))
        if q == "speed":
            res["iq_rms"] = measures.sd(measures.window(t, tr["iq"], m["steady_from"], t1))
        if bus:
            res["bus_max"] = max(measures.window(bus["t"], bus["vbus"], p["t"], t1))
        if p.get("delta") is not None:
            res["delta_error"] = (m["mean"] - prev_mean - p["delta"]) if prev_mean is not None else math.nan
        prev_mean = m["mean"]
        out[key] = {"quantity": q, "t0": p["t"], "t1": t1, "target": p["target"], "steady_from": m["steady_from"],
                    "delta": p.get("delta"), "values": res}
    out.update(align_out)
    a = {"measures": out, "health": health, "info": info, "events": events, "trace": tr}
    if bus:
        a["bus"] = bus
    return dict(a, stopped=stop[0], not_reached=not_reached) if stop else a


def calibration_scenarios(calib, motors):
    """The generated scenarios of tests/calibration.yaml: every run x example x case; a case with a sweep gives one
    scenario per value (a model value, or a factor of the motor's own value with scale: true)."""
    out = {}
    for run in calib.get("runs") or []:
        for ex in run["examples"]:
            for name in run["cases"]:
                case = dict(calib["cases"][name])
                sweep = case.pop("sweep", None)
                points = [(None, None)] if not sweep else [(sweep["key"], v) for v in sweep["values"]]
                for key, val in points:
                    sc = dict(case, example=ex, motor=run["motor"], src_file="calibration.yaml",
                              src_needles=["  %s:" % name])
                    sc["series"] = (run.get("series") or {}).get(name, case.get("series", "full"))
                    over = merge(run.get("override") or {}, case.get("override") or {})
                    sid = "%s/%s" % (ex, name)
                    if key is not None:
                        v = motors[run["motor"]]["model"][key] * val if sweep.get("scale") else val
                        over = merge(over, {"model": {key: v}})
                        # e.g. position_mag_offset0p37, motor_values_xR2 (R x 2)
                        tag = ("x" if sweep.get("scale") else "") + key
                        sid += "_%s%s" % (tag, ("%g" % val).replace(".", "p").replace("-", "m"))
                        sc["summary"] = "%s (%s %s %g)" % (case.get("summary", name), key, "x" if sweep.get("scale") else "=", val)
                    sc["override"] = over
                    out[sid] = sc
    return out


def alignment_truth(cfg):
    """The sensor direction and zero electric angle a correct alignment finds on the simulated motor (model frame:
    the library's electrical angle 0 is the rotor's d axis on phase A, model angle th). The library's angle is
    dir * pp * sensor_angle - zero, so zero = dir * pp * sensor_angle - th, the same at any rotor position.
      magnetic: sensor angle = sign * mechanical angle + mag_offset turns: zero = sign * pp * 2 pi * mag_offset
      encoder: counts from the power-up rotor angle th0 (electrical), or from the index (enc_index turn after it)
                once the index search found it: zero = -(th0 + pp * 2 pi * enc_index); the library reads the
                simulated encoder's A/B order as Direction CCW (CW when mounted the other way round, sensor_rev).
                The index is high during one line (4 counts) and the library resets its count at each rising edge,
                met from either side: the count then starts 3 counts further, so the right zero is anywhere in
                [zero - pp * 2 pi * 3 / cpr, zero] ("width")
      hall: the hall edges of the model put the sector centres on the true angle with zero 2 pi / 3 (Direction CCW);
            the alignment finds it within half a sector (+-30 electrical deg)"""
    pp = cfg.get("pp", 11)
    rev = cfg.get("sensor_rev", 0) != 0
    if "pin_hall_a" in cfg:
        return {"sensor": "hall", "direction": "CCW", "zero": 2 * math.pi / 3, "about": "hall sensors"}
    if cfg.get("ppr", 0) > 0:
        th0 = cfg.get("th0", 20) * math.pi / 180
        idx = "pin_enc_i" in cfg
        at = int(cfg.get("enc_index", 0.3) * 4 * cfg["ppr"]) / (4 * cfg["ppr"]) if idx else 0.0
        return {"sensor": "encoder", "direction": "CW" if rev else "CCW",
                "zero": (-(th0 + pp * 2 * math.pi * at)) % (2 * math.pi),
                "width": pp * 2 * math.pi * 3 / (4 * cfg["ppr"]) if idx else 0.0,
                "about": "encoder%s, %s" % (" reversed" if rev else "", "index at %.3g turn" % at if idx else "no index")}
    off = cfg.get("mag_offset", 0.1)
    return {"sensor": "magnetic", "direction": "CCW" if rev else "CW",
            "zero": ((-1 if rev else 1) * pp * 2 * math.pi * off) % (2 * math.pi),
            "about": "magnetic sensor%s, zero at %g turn" % (" reversed" if rev else "", off)}


def unit_key(measure, quantity):
    return quantity if measure in ("abs_mean_error", "ripple_pp", "ripple_rms", "mean", "delta_error") else \
        ("iq" if measure == "iq_rms" else measure)


FAILED_REF = ("fail", "dev fails too", "known bug")


def not_compared(c):
    """A failed comparison with a reference run that failed itself (a motor that did not turn has no ripple): it does not count."""
    if not c["ok"] and c.get("kind") == "reference" and "value" in c:
        c.update(ok=True, detail="not compared: the reference run failed")


def step_of(c):
    """The part of a scenario a check is about: its measured phase, or the check itself."""
    return c.get("of") or c["name"]


def to_confirm(checks, ref):
    """{step: runs of spread.CONFIRM that must pass}: the steps of a failed scenario that may depend on details
    (suite/spread.py). None if another check fails. In a scenario that the reference fails too: only what is new."""
    may = (ref or {}).get("_unstable", ())
    checks = [c for c in checks if c.get("new")] or checks
    bad = {}
    for c in checks:
        if not c["ok"]:
            if not spread.may_vary(c) and c["name"] not in may:
                return {}
            bad.setdefault(step_of(c), []).append(c)
    return {k: 1 if k in may else spread.needed(x) for k, x in bad.items()}


def undecided(ref):
    """The checks that dev itself fails in a good part of its varied runs (spread.OFTEN): one run does not tell two
    versions apart, only how often it fails (count_often). Never a crash or a monitor (overcurrent...)."""
    unstable = (ref or {}).get("_unstable") or {}
    return {step for step, n in unstable.items() if n >= spread.OFTEN and step != "run" and not step.startswith("monitor ")}


def failures(batches, names):
    """{check: runs of these batches of judged results that fail it}; a run that stopped before its end fails them all."""
    out = dict.fromkeys(names, 0)
    for checks in batches:
        bad = {c["name"] for c in checks if not c["ok"]} | {step_of(c) for c in checks if not c["ok"]}
        for n in names:
            out[n] += n in bad or "run" in bad
    return out


def count_often(scen, names, play):
    """{scenario: {check: runs that fail it, out of spread.MANY}} for the checks `names` ({scenario: checks})."""
    todo, seen = [s for s in scen if names.get(s["id"])], {}
    runs = [(s, dict(spread.varied(s, change), id="%s~%d" % (s["id"], k))) for k, change in enumerate(spread.MANY) for s in todo]
    results = play([v for _, v in runs], "often") if runs else {}
    for s, v in runs:
        seen.setdefault(s["id"], []).append(judge(s, results[v["id"]], None)["checks"])
    return {sid: failures(x, names[sid]) for sid, x in seen.items()}


def judge_often(scen, ref, verdicts, play):
    """The checks that dev fails now and then: fails when this version fails them clearly more often (spread.CHANCE)."""
    names = {s["id"]: (ref.get(s["id"]) or {}).get("_often") for s in scen
             if verdicts[s["id"]]["status"] in ("pass", "dev fails too") and not verdicts[s["id"]].get("no_build")}
    for sid, now in count_often(scen, names, play).items():
        v, dev = verdicts[sid], names[sid]
        found = spread.compare_often(dev, now)
        v["often"] = {c: [dev[c], now[c]] for c in sorted(dev)}
        v["note"] = "failures in %d varied runs, dev and this version: " % len(spread.MANY) + ", ".join(
            "%s %d / %d" % (c, *x) for c, x in v["often"].items())
        v["better"] = sorted(c for c, x in found.items() if x == "better")
        worse = [c for c, x in found.items() if x == "worse"]
        if worse:
            v["status"] = "fail"
            v["checks"] = v["checks"] + [{"name": c, "ok": False, "kind": "often", "detail": "fails in %d of %d varied runs (dev: %d)" % (
                now[c], len(spread.MANY), dev[c])} for c in sorted(worse)]


# what a random sequence of commands (suite/fuzz.py) on a hub motor can do or not, depending on the exact start
CHANCE, CHANCE_IN = "monitor overcurrent", "fuzz/edge_hub_hall/"


def of_chance(s, v, ref):
    """A sequence of random commands that fails by an overcurrent alone. Some of them are chaotic: the current runs
    away or not when the board starts a few us later, on dev as well (`_chance`: how many of spread.MANY). One run says nothing."""
    return s["id"].startswith(CHANCE_IN) and v["status"] == "fail" and "_chance" in (ref or {}) and \
        {c["name"] for c in v["checks"] if not c["ok"] and c.get("kind") != "reference"} == {CHANCE}


def judge_chance(scen, ref, verdicts, play):
    """Those sequences: a failure only if this version has the overcurrent clearly more often than dev."""
    names = {s["id"]: [CHANCE] for s in scen if of_chance(s, verdicts[s["id"]], ref.get(s["id"]))}
    for sid, now in count_often(scen, names, play).items():
        dev, v = ref[sid]["_chance"], verdicts[sid]
        said = "overcurrent in %d of %d varied runs (dev: %d)" % (now[CHANCE], len(spread.MANY), dev)
        if spread.compare_often({CHANCE: dev}, now).get(CHANCE) == "worse":
            for c in v["checks"]:
                if c["name"] == CHANCE and not c["ok"]:
                    c["detail"] = said + "; " + c["detail"]
        else:
            v.update(status="pass", note="random commands: " + said)
            for c in v["checks"]:
                c.update({} if c["ok"] else {"ok": True, "unsure": True})


def new_failures(failed, ref):
    """In a scenario that the reference fails too (known bug or not): the failed checks with a limit of their own
    (never settled, monitor, limit, wrong reply) that the reference passes. The measures compared with the reference say
    nothing there. Nothing is known when the reference stopped before its end."""
    was = (ref or {}).get("_failed")
    if not was or "run" in was or ref.get("_status") not in FAILED_REF:
        return []
    return [c for c in failed if c.get("kind") != "reference" and c["name"] not in was]


def judge(s, a, ref, by_phase=False, unsure=()):
    """Checks of one scenario: health, absolute limits, reference. ref: {phase key: {measure: value}} or None.
    by_phase: the caller knows which phases failed in the reference (phased.py).
    unsure: the steps that passed when the scenario was played again a little varied: they do not fail it."""
    if a.get("build_error"):
        # nothing ran: the only check is the build. A failure even for a known bug or a scenario that fails on the
        # reference, unless the reference does not build it either
        same = ref is not None and ref.get("_status") == "no build"
        return {"status": "dev fails too" if same else "fail", "checks": list(a["health"]), "no_build": True}
    checks = list(a["health"])
    lim = s["limits"]
    rc = s["reference"]
    for key, ph in a["measures"].items():
        q = ph["quantity"]
        v = ph["values"]
        for name in ("overshoot_pct", "settling_time"):
            if name in v:
                checks.append({"name": "%s %s" % (key, name), "kind": "limit", "value": v[name], "limit": lim[name],
                               "ok": v[name] <= lim[name]})
        if "zero_error" in v:  # alignment: within the sensor's resolution (hall: half a sector)
            name = "zero_error_hall" if ph.get("sensor") == "hall" else "zero_error"
            checks.append({"name": "%s zero_error" % key, "kind": "limit", "value": v["zero_error"],
                           "limit": lim[name], "ok": v["zero_error"] <= lim[name], "detail": ph.get("detail")})
        if "delta_error" in v:
            most = min(lim["delta_error"], lim.get("delta_error_part", math.inf) * abs(ph.get("delta") or math.inf))
            checks.append({"name": "%s delta_error" % key, "kind": "limit", "value": v["delta_error"],
                           "limit": most, "ok": abs(v["delta_error"]) <= most})
        if ref is None:
            continue
        rv = ref.get(key)
        rng = (ref.get("_range") or {}).get(key) or {}  # what the reference version covers by itself (suite/spread.py)
        for name, val in v.items():
            # an angle hold is measured in the sensor frame, whose zero depends on the start-up: only the moves
            # between holds (delta_error) are compared
            if name == "delta_error" or (name == "mean" and q == "angle"):
                continue
            r = rv.get(name) if rv else None
            if r is None:
                checks.append({"name": "%s %s" % (key, name), "kind": "reference", "value": val, "ref": None,
                               "ok": True, "detail": "no reference value"})
                continue
            ab = rc["abs"].get(unit_key(name, q), 0)
            lo, hi = rng.get(name) or (r, r)
            if q == "iq" and "abs_iq" in rc:  # the margin is what dev itself moves by, at least the resolution
                least = dict(rc["abs_iq"], **rc.get("abs_iq_zero", {}) if ph.get("target") == 0 else {})
                ab = max(least.get(name, 0), hi - lo)
                if name in ("settling_time", "rise_time"):
                    ab = max(ab, rc["iq_loops"] * s["loop_us"] * 1e-6)
            elif name == "settling_time" and "trace_samples" in rc:  # what dev moves by, at least the trace's resolution
                ab = max(hi - lo, rc["trace_samples"] * s["rec_dt"])
            if name in LOWER_IS_BETTER:
                bound = hi * (1 + rc["rel"]) + ab
                ok = val <= bound
            else:
                bound = rc["rel"] * abs(r) + ab
                ok = lo - rc["rel"] * abs(lo) - ab <= val <= hi + rc["rel"] * abs(hi) + ab
            checks.append({"name": "%s %s" % (key, name), "of": key, "kind": "reference", "value": val, "ref": r,
                           "limit": bound, "ok": ok, "lower_is_better": name in LOWER_IS_BETTER})
            if name in rng:
                checks[-1]["range"] = [lo, hi]
        if ref is not None and rv is None:
            checks.append({"name": key, "kind": "reference", "ok": True, "detail": "phase not in the reference"})
    if ref is not None:
        for key in [k for k in ref if not k.startswith("_") and "stopped" not in a]:
            if key not in a["measures"] and key not in ref.get("_optional", []) \
                    and not any(c["name"] == key for c in checks):
                checks.append({"name": key, "kind": "reference", "ok": False,
                               "detail": "measured in the reference, not here (phase never settled?)"})
    for c in s.get("compare") or []:
        # a measure of one phase against the same measure of another phase of the same run, e.g. the speed ripple
        # with the calibrated sensor at most half of the ripple with the raw sensor
        k1 = next((k for k in a["measures"] if k.startswith("p%d " % c["phase"])), None)
        k0 = next((k for k in a["measures"] if k.startswith("p%d " % c["of_phase"])), None)
        name = "p%d %s <= %g x p%d" % (c["phase"], c["measure"], c["at_most"], c["of_phase"])
        if k1 is None or k0 is None:
            checks.append({"name": name, "ok": False, "detail": "phase not measured"})
            continue
        v1, v0 = a["measures"][k1]["values"][c["measure"]], a["measures"][k0]["values"][c["measure"]]
        checks.append({"name": name, "kind": "limit", "value": v1, "limit": c["at_most"] * v0,
                       "ok": v1 <= c["at_most"] * v0})
    unsure = set(unsure) | (set() if by_phase else undecided(ref))
    for c in checks:
        if not c["ok"] and (step_of(c) in unsure or c["name"] in unsure):
            c.update(ok=True, unsure=True)
    if not by_phase and ref is not None and ref.get("_status") in FAILED_REF and \
            all(c["ok"] or c.get("kind") == "reference" and "value" in c for c in checks):
        # what failed in the reference works now: its numbers say nothing, the bug is gone
        for c in checks:
            not_compared(c)
    failed = [c for c in checks if not c["ok"]]
    if any(c["name"] == "run" for c in failed):
        # a crash or a run stopped before its end hides everything else: never excused by a known bug or by a reference
        # that fails another check
        return {"status": "fail", "checks": checks}
    new = new_failures(failed, ref)
    if new:
        for c in new:
            c["new"] = True
        return {"status": "fail", "checks": checks, "note": "not failed by dev: " + ", ".join(sorted(c["name"] for c in new))}
    known_only = s.get("known_checks") and (ref or {}).get("_status") == "known bug"  # the reference fails nothing else
    if failed and ref is not None and ref.get("_status") in FAILED_REF and not s.get("known_bug") and not known_only:
        # the reference version fails this scenario too (e.g. a motor / board variant it cannot handle): shown, not
        # counted as a regression
        return {"status": "dev fails too", "checks": checks}
    for k in s.get("known_checks", []):  # a reported bug of some checks only: another failure stays a failure
        if all(fnmatch.fnmatch(c["name"], k["check"]) for c in failed):
            return {"status": "known bug" if failed else "pass", "checks": checks,
                    "note": k["about"] if failed else "known bug not reproduced: fixed?"}
    if s.get("known_bug"):  # reported bug: shown, does not fail the suite; passing means it may be fixed
        return {"status": "known bug" if failed else "pass", "checks": checks,
                "note": None if failed else "known bug not reproduced: fixed?"}
    often = sorted({c["name"] for c in checks if c.get("unsure")} if not by_phase and not unsure - undecided(ref) else ())
    return dict({"status": "fail" if failed else "pass", "checks": checks},
                **({"note": "dev fails it now and then: " + ", ".join(often)} if often and not failed else {}))


# ------------------------------------------------------------------------------------------------ running
def _sha(path):
    with open(path, "rb") as f:
        return hashlib.sha256(f.read()).hexdigest()


def _read(path):
    try:
        with open(path) as f:
            return f.read()
    except OSError:
        return None


def run_library(spec, scen, args, out_dir, post=None):
    """Builds the library and the examples, runs every scenario. Returns (library info, {id: analysis}).
    post(scenario, analysis): if given, stored instead of the analysis, called as soon as a run is analysed (lets the
    caller drop the trace of each run: a large suite cannot keep every trace in memory)."""
    lib = library.resolve(spec, os.path.join(args.cache, "lib"))
    print("library %s: %s (%s)" % (spec, lib["sha"], lib["path"]), flush=True)
    t0 = time.time()
    objs = {}  # per architecture ("32": examples marked arch: 32, unsigned long of 32 bits as on the MCUs)
    lib_err = {}  # {library file that does not compile: build error}
    for arch in sorted({s.get("arch", "64") for s in scen}):
        objs[arch], errs = build.build_library(lib["path"], os.path.join(args.cache, "build"), args.jobs,
                                               reuse=lib["repo"] != "local", arch=arch)
        for f, e in errs.items():
            lib_err.setdefault(f, e)
    if lib_err:
        lib["build_errors"] = lib_err
    for ln in sorted({e["line"] for e in lib_err.values()}):
        print("  DOES NOT COMPILE           %s" % ln, flush=True)
    drivers = None  # Arduino-FOC-drivers, only when a sketch uses it (SmoothingSensor, MXLEMMING observer...)
    if any(s["drivers"] for s in scen):
        drivers = library.resolve(args.drivers, os.path.join(args.cache, "lib"))
        lib["drivers"] = {k: v for k, v in drivers.items() if k != "path"}
        print("drivers %s: %s" % (args.drivers, drivers["sha"]), flush=True)
    firsts = {}
    for s in scen:
        firsts.setdefault(s["example"], s)

    def built(ex):
        """(program, None) or (None, build error) of an example."""
        first = firsts[ex]
        paths, base = first["ino"], (ROOT if first["ino_root"] == "suite" else lib["path"])
        ino = next((os.path.join(base, p) for p in paths if os.path.exists(os.path.join(base, p))), None)
        exe = os.path.join(out_dir, "bin", ex)
        if ino is None:
            return None, build.build_error("example not found in this library version: %s" % paths[0], lib["path"])
        if first.get("derive"):
            os.makedirs(os.path.dirname(exe), exist_ok=True)
            derived = os.path.join(out_dir, "bin", ex + ".ino")
            err = build.derive(first["derive"], ino, derived)
            if err:
                return None, build.build_error(err, lib["path"])
            ino = derived
        arch = first.get("arch", "64")
        err = build.build_example(lib["path"], ino, objs[arch], exe, arch,
                                  drivers["path"] if drivers and first["drivers"] else None, first["drivers"],
                                  first["defines"])
        if not err:
            return exe, None
        e = build.build_error(err, lib["path"])
        if lib_err and e["line"].startswith("link error: undefined reference"):
            # the sketch needs a library file left out because it does not compile: that file is the cause
            e = dict(next(iter(lib_err.values())), files=sorted(lib_err))
        return None, e

    bins, build_err = {}, {}
    with ThreadPoolExecutor(args.jobs) as pool:
        for ex, (exe, e) in zip(sorted(firsts), pool.map(built, sorted(firsts))):
            if e:
                build_err[ex] = e
            else:
                bins[ex] = exe
    print("  built in %.1f s" % (time.time() - t0), flush=True)
    if getattr(args, "programs", None):
        unchanged.write_programs(args.programs, bins, scen)
        raise SystemExit(0)

    def directory(s):
        return os.path.join(out_dir, "runs", s["id"].replace("/", "__"))

    def result(s):
        return (s["id"], {"dir": directory(s)}) if os.path.exists(os.path.join(directory(s), "info.txt")) else None

    def prepared(s):
        """The result of a scenario that does not have to run, or None once its directory is ready."""
        d = directory(s)
        os.makedirs(d, exist_ok=True)
        if s["example"] not in bins:
            return s["id"], {"build_error": build_err[s["example"]]}
        cfg = os.path.join(d, "scenario.cfg")
        if getattr(args, "reuse_runs", False) and os.path.exists(os.path.join(d, "info.txt")) and os.path.exists(cfg):
            # same scenario already played in this directory (same cfg, same build): keep its result
            write_cfg(s, cfg + ".new")
            with open(cfg) as f1, open(cfg + ".new") as f2:
                same = f1.read() == f2.read()
            os.remove(cfg + ".new")
            if same and _read(os.path.join(d, "bin.sha256")) == _sha(bins[s["example"]]):
                return s["id"], {"dir": d}
        write_cfg(s, cfg)
        if getattr(args, "reuse_runs", False):
            with open(os.path.join(d, "bin.sha256"), "w") as f:
                f.write(_sha(bins[s["example"]]))
        info = os.path.join(d, "info.txt")
        if os.path.exists(info):  # of an earlier run in this directory
            os.remove(info)

    def start(group):
        files = [f for s in group for f in (os.path.join(directory(s), "scenario.cfg"), directory(s))]
        return subprocess.Popen([bins[group[0]["example"]]] + files, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)

    def one(s):
        p = start([s])
        try:
            p.wait(args.timeout)
        except subprocess.TimeoutExpired:
            p.terminate()  # the simulator writes what it has (sim/hal.cpp), so the report can say how far it got
            try:
                p.wait(30)
            except subprocess.TimeoutExpired:
                p.kill()
                p.wait()
                return s["id"], {"timeout": args.timeout}
        # no file: the simulated firmware crashed (e.g. segfault)
        return result(s) or (s["id"], {"crash": "the simulator stopped without a result (exit code %d): the sketch or the "
                                                "library crashed, see %s" % (p.returncode, directory(s))})

    def together(group):
        """Runs that start the same way (share.py), in one process. Those without a result, or not finished, are played alone:
        what the report says of them does not depend on the others."""
        out = [(s, prepared(s)) for s in group]
        done, todo = [r for _, r in out if r], [s for s, r in out if not r]
        if len(todo) > 1:
            p = start(todo)
            try:
                p.wait(args.timeout * len(todo))
            except subprocess.TimeoutExpired:
                p.kill()  # its copies stop with it
                p.wait()
            left = []
            for s in todo:
                r = result(s)
                if r and "\nexit=0\n" in _read(os.path.join(directory(s), "info.txt")):
                    done.append(r)
                else:
                    left.append(s)
            todo = left
            for s in todo:
                if result(s):
                    os.remove(os.path.join(directory(s), "info.txt"))
        return done + [one(s) for s in todo]

    t0 = time.time()
    batches = [[s] for s in scen] if getattr(args, "alone", False) else share.groups(scen)
    batches.sort(key=lambda b: -share.length(b) * b[0]["cfg"].get("pwm", 25000))  # the longest first: no long run left at the end
    with ThreadPoolExecutor(args.jobs) as ex:
        runs = dict(r for rs in ex.map(together, batches) for r in rs)
    print("  ran %d scenarios in %.1f s" % (len(scen), time.time() - t0), flush=True)

    def analysed(s):
        r = runs[s["id"]]
        if "dir" in r:
            a = analyse(s, r["dir"])
            a["dir"] = r["dir"]
        elif "build_error" in r:
            e = r["build_error"]
            a = {"measures": {}, "health": [{"name": "build", "ok": False, "detail": e["line"]}], "info": {}, "events": [],
                 "build_error": e}
        else:
            detail = r["crash"] if "crash" in r else "no result after %d s (wall clock)" % r["timeout"]
            a = {"measures": {}, "health": [{"name": "run", "ok": False, "detail": detail}], "info": {}, "events": []}
        return post(s, a) if post else a
    return lib, dict(zip([s["id"] for s in scen], share.on_all_processors(analysed, scen, args.jobs)))


def reference_of(results, verdicts=None, failed=False):
    """Measures per scenario; "_status": the verdict of the reference run itself (health and limits only); "_failed":
    its failed checks (spread.add_spread, new_failures)."""
    ref = {sid: {k: ph["values"] for k, ph in a["measures"].items()} for sid, a in results.items()}
    for sid, v in (verdicts or {}).items():
        ref[sid]["_status"] = "no build" if v.get("no_build") else v["status"]
        if failed:
            ref[sid]["_failed"] = [c["name"] for c in v["checks"] if not c["ok"]]
    return ref


def confirm(scen, ref, results, verdicts, play):
    """Plays the scenarios that fail again, a little varied: a step that passes often enough is not a regression
    (suite/spread.py)."""
    left = {}
    for s in scen:
        if verdicts[s["id"]]["status"] == "fail" and not verdicts[s["id"]].get("no_build"):
            todo = to_confirm(verdicts[s["id"]]["checks"], ref.get(s["id"]))
            if todo:
                left[s["id"]] = (s, todo, dict.fromkeys(todo, 0))
    for k in range(len(spread.CONFIRM)):
        again = [spread.confirming(s, k) for s, need, passed in left.values() if spread.undecided(need, passed, k)]
        if not again:
            break
        for sid, a in play(again, "varied%d" % k).items():
            s, need, passed = left[sid]
            bad = {step_of(c) for c in judge(s, a, ref.get(sid) or {})["checks"] if not c["ok"]}
            if "run" in bad:  # stopped before the end: nothing is known of the steps after
                continue
            for step in need:
                passed[step] += step not in bad
    for sid, (s, need, passed) in left.items():
        passed = {step for step, n in need.items() if passed[step] >= n}
        if passed:
            verdicts[sid] = judge(s, results[sid], ref.get(sid) or {}, unsure=passed)
            if verdicts[sid]["status"] == "pass":
                verdicts[sid]["note"] = "differs from dev, but not every time: " + ", ".join(sorted(passed))


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--lib", default="dev", help="library to test: local path or [owner/repo@]ref (default: dev)")
    ap.add_argument("--drivers", default=DEFAULT_DRIVERS,
                    help="Arduino-FOC-drivers version for the sketches that use it (default: pinned dev commit)")
    ap.add_argument("--series", default="quick", choices=["quick", "full"], help="quick (default) or full")
    ap.add_argument("--filter", default="*", help="only scenario ids matching this glob, e.g. 'velocity_hall/*'; several separated by commas")
    g = ap.add_mutually_exclusive_group()
    g.add_argument("--against", help="reference = a live run of this library (e.g. dev) instead of the stored file")
    g.add_argument("--reference", default=DEFAULT_REFERENCE, help="reference file (default tests/reference/dev.json)")
    g.add_argument("--no-reference", action="store_true", help="health and absolute limits only")
    ap.add_argument("--save-reference", help="write the measures of this run as a reference file")
    ap.add_argument("--out", default=os.path.join(ROOT, "out"), help="output directory (default out/)")
    ap.add_argument("--cache", default=os.path.join(ROOT, ".cache"), help="library and object cache")
    ap.add_argument("--jobs", type=int, default=os.cpu_count() or 2)
    ap.add_argument("--timeout", type=int, default=300, help="wall-clock limit per scenario [s]")
    ap.add_argument("--build", choices=list(build.BUILDS), default="computer", help=build.BUILD_HELP)
    ap.add_argument("--alone", action="store_true",
                    help="play each scenario from power-up, even when others start the same way (suite/share.py)")
    ap.add_argument("--programs", metavar="FILE", help="only build, and write what identifies each program (suite/unchanged.py)")
    ap.add_argument("--same", metavar="FILE", help="the programs that are the same as with the reference: their scenarios are "
                    "not played (suite/unchanged.py)")
    ap.add_argument("--plots", default="all", choices=["all", "fail", "none"])
    ap.add_argument("--list", action="store_true", help="list the scenarios and exit")
    args = ap.parse_args()

    examples = load_yaml("examples.yaml")["examples"]
    motors = load_yaml("motors.yaml")["motors"]
    spec = load_yaml("scenarios.yaml")
    edge = load_yaml("edge_cases.yaml")  # reported edge-case bugs, same format (known_bug marks them)
    spec["scenarios"] = dict(spec.get("scenarios") or {}, **(edge.get("scenarios") or {}))
    calib = load_yaml("calibration.yaml")  # start-up routines: one test per routine, on several motors and values
    examples.update(calib.get("examples") or {})
    spec["scenarios"].update(calib.get("scenarios") or {})
    spec["scenarios"].update(calibration_scenarios(calib, motors))
    spec["scenarios"].update(fuzz.scenarios(load_yaml("fuzz.yaml")))  # random campaign, full series
    feat = load_yaml("features.yaml")  # library examples and modes added later (same format as above, own file)
    examples.update(feat.get("examples") or {})
    for qty, profs in (feat.get("profiles") or {}).items():
        spec["profiles"].setdefault(qty, {}).update(profs)
    spec["matrix"] = list(spec.get("matrix") or []) + [dict(m, src_file="features.yaml") for m in feat.get("matrix") or []]
    spec["scenarios"].update(feat.get("scenarios") or {})
    variants = load_yaml("variants.yaml")["variants"]
    scen = [s for s in apply_variants(expand(examples, motors, spec), variants)
            if (args.series == "full" or s["series"] == "quick") and any(fnmatch.fnmatch(s["id"], f) for f in args.filter.split(","))]
    for s in scen:  # the bugs that only show in ARM code; the stored reference is made on a PC, where these runs pass
        s["known_checks"] = [k for k in spec["known_bugs"] if fnmatch.fnmatch(s["id"], k["match"]) and
                             (k.get("processor") != "arm" or build.on_arm(args.build))]
    if args.list:
        for s in scen:
            print("%-45s %-6s %s" % (s["id"], s["series"], " ".join("@%g %s" % c for c in s["commands"])))
        return 0
    for s in scen:
        s["arch"] = build.arch_of(args.build, s["arch"])
    if not scen:
        print("no scenario matches")
        return 2
    os.makedirs(args.out, exist_ok=True)
    public.clear(args.out)
    started = datetime.datetime.now(datetime.timezone.utc).strftime("%Y-%m-%d %H:%M UTC")

    ref, ref_info = None, None
    if args.against:
        ref_lib, ref_results = run_library(args.against, scen, args, os.path.join(args.out, "against"))
        if ref_lib.get("build_errors"):
            print("the reference %s does not compile: nothing to compare with" % args.against)
            return 2
        ref = reference_of(ref_results, {s["id"]: judge(s, ref_results[s["id"]], None) for s in scen}, failed=True)
        ref_info = {"source": "live run", "library": ref_lib}
    elif not args.no_reference and os.path.exists(args.reference):
        with open(args.reference) as f:
            stored = json.load(f)
        ref = stored["scenarios"]
        ref_info = {"source": os.path.relpath(args.reference, ROOT), "library": stored["library"],
                    "compiler": stored.get("compiler")}

    play, kept = unchanged.split(scen, unchanged.read(args.same, "examples") if ref is not None else ())
    lib, results = run_library(args.lib, play, args, os.path.join(args.out, "lib"))
    verdicts = {}
    for s in kept:
        results[s["id"]], verdicts[s["id"]] = unchanged.example(s, ref.get(s["id"]) or {})
    for s in play:
        r = ref.get(s["id"]) if ref is not None else None
        if ref is not None and r is None:
            r = {}
        verdicts[s["id"]] = judge(s, results[s["id"]], r if ref is not None else None)

    def again(batch, sub):
        return run_library(args.lib, batch, args, os.path.join(args.out, sub))[1]
    if ref is not None:
        confirm(play, ref, results, verdicts, again)
        judge_often(play, ref, verdicts, again)
        judge_chance(play, ref, verdicts, again)

    meta = {"started": started, "library": lib, "series": args.series, "filter": args.filter, "build": args.build,
            "compiler": build.compiler_version(build.BUILDS[args.build]), "reference": ref_info,
            "flags": " ".join(build.FLAGS + build.ARCH_FLAGS[build.BUILDS[args.build]])}
    if args.save_reference and lib.get("build_errors"):
        print("reference not written: the library does not compile")
    elif args.save_reference:
        os.makedirs(os.path.dirname(os.path.abspath(args.save_reference)), exist_ok=True)

        def stored(res):
            return reference_of(res, {s["id"]: judge(s, res[s["id"]], None) for s in scen}, failed=True)
        # the same runs a little varied: what this version covers by itself
        refd = spread.add_spread(stored(results), [stored(again([spread.varied(s, c) for s in scen], "varied%d" % k))
                                                   for k, c in enumerate(spread.REFERENCE)])
        # what it fails now and then: how often
        for sid, n in count_often(scen, {s["id"]: undecided(refd[s["id"]]) for s in scen if not s.get("known_bug")}, again).items():
            refd[sid]["_often"] = n
        for sid, n in count_often(scen, {s["id"]: [CHANCE] for s in scen if s["id"].startswith(CHANCE_IN)}, again).items():
            refd[sid]["_chance"] = n[CHANCE]  # 0 too: a sequence that dev passes 20 times can still have a start that fails
        spread.save(args.save_reference, {
            "library": {k: v for k, v in lib.items() if k != "path"}, "compiler": meta["compiler"], "created": started,
            "scenarios": refd})
        print("reference written: %s" % args.save_reference)
    report.write(args.out, meta, scen, results, verdicts, args.plots, list(variants))
    public.write(args.out, "examples", lib, args.build, {i: (v["status"], report.short_reason(v)) for i, v in verdicts.items()})
    nfail = sum(v["status"] == "fail" for v in verdicts.values())
    nknown = sum(v["status"] == "known bug" for v in verdicts.values())
    ndev = sum(v["status"] == "dev fails too" for v in verdicts.values())
    if kept:
        print("  " + unchanged.line(len(kept), len(scen)))
    for k, title in (("fail", "FAILED"), ("known bug", "known bug"), ("dev fails too", "fails on the reference too")):
        for sid in sorted(i for i, v in verdicts.items() if v["status"] == k):
            print("  %-26s %s" % ("DOES NOT COMPILE" if k == "fail" and verdicts[sid].get("no_build") else title, sid))
    print("%d scenarios, %d passed, %d failed%s%s%s  ->  %s" % (
        len(scen), len(scen) - nfail - nknown - ndev, nfail, report.build_count(lib, verdicts.values()), ", %d known bugs" % nknown if nknown else "",
        ", %d fail on the reference too" % ndev if ndev else "",
        os.path.join(args.out, "report.md")))
    return 1 if nfail or lib.get("build_errors") else 0


if __name__ == "__main__":
    public.run(main)
