"""The utility examples of the library (examples/utils), played by suite/targeted.py: tests/utility_examples.yaml says what each one
is connected to and what happens to it. They are compiled as they are, so the checks are made here, on what the sketch printed and
on the true state of the simulated motor (trace.csv)."""
import bisect
import csv
import math
import os
import re

import build
import run_suite

DIR = "examples/utils/"


class Missing(Exception):
    """The tested version of the library does not have this example."""


def cases(family, spec, motors, settings):
    """The cases of tests/utility_examples.yaml, as those of targeted.expand()."""
    out = []
    for name, x in spec["examples"].items():
        motor = x.get("motor", "gimbal")
        cfg = dict(motors[motor]["model"], **settings)
        cfg.update(x["set"], tsim=x["run"], loop_us=x.get("loop_us", 100))
        if x.get("ends") == "frozen":
            cfg["frozen_s"] = 1
        lines = ["$%r %s" % (float(t), s) for t, s in x.get("early", [])] + ["@%r %s" % (float(t), s) for t, s in x.get("steps", [])]
        out.append({"id": "%s/%s" % (family, name), "family": family, "motor": motor, "axes": {"example": name}, "cfg": cfg, "lines": lines,
                    "example": x, "sketch": "utils-" + os.path.splitext(x["path"])[0].replace("/", "-"), "arch": "64", "drivers": []})
    return out


def prepare(lib, example, exe):
    """The sketch as the Arduino IDE gives it to the compiler."""
    ino = os.path.join(lib, DIR + example["path"])
    if not os.path.exists(ino):
        raise Missing("this version of the library does not have this example")
    os.makedirs(os.path.dirname(exe), exist_ok=True)
    build.prototypes(ino, exe + ".ino")
    return exe + ".ino"


# ------------------------------------------------------------------------------------------------ what the run left
NUMBER = r"(-?(?:\d+\.?\d*|nan|inf))"


class Run:
    """lines: [(time after setup() [s], text)] printed by the sketch; at(t, column): the true state of the motor."""

    def __init__(self, d, cfg):
        self.cfg = cfg
        with open(os.path.join(d, "info.txt")) as f:
            self.info = dict(ln.strip().split("=") for ln in f if "=" in ln)
        self.t0 = max(0.0, float(self.info["t_setup"]))  # 0: setup() did not return
        with open(os.path.join(d, "serial_timed.log"), errors="replace") as f:
            rows = [re.match(r"(\d+\.\d{3}) (.*)", ln.rstrip("\n")) for ln in f]
        self.lines = [(float(m[1]) - self.t0, m[2]) for m in rows if m]
        with open(os.path.join(d, "trace.csv")) as f:
            self.trace = [{k: float(v) for k, v in r.items()} for r in csv.DictReader(f)]
        self.times = [r["t"] - self.t0 for r in self.trace]

    def at(self, t, column):
        k = min(max(1, bisect.bisect_left(self.times, t)), len(self.times) - 1)
        t1, t2 = self.times[k - 1], self.times[k]
        a, b = self.trace[k - 1][column], self.trace[k][column]
        return a + (b - a) * min(1, max(0, (t - t1) / (t2 - t1))) if t2 > t1 else b

    def mean(self, t1, t2, column):
        x = [r[column] for t, r in zip(self.times, self.trace) if t1 <= t <= t2]
        return sum(x) / len(x) if x else math.nan

    def find(self, pattern, t1=-1e9, t2=1e9):
        """[(time, groups)] of the lines that hold the pattern."""
        return [(t, m.groups()) for t, s in self.lines if t1 <= t <= t2 for m in [re.search(pattern, s)] if m]


def near(name, value, true, error, unit=""):
    return abs(value - true) <= error, name, "%.5g%s, must be %.5g ± %.3g" % (value, unit, true, error)


def phases(steps, end):
    """[(start, end, speed)] of the movement made by the hand."""
    x = [(t, float(s[6:])) for t, s in steps if str(s).startswith("!hand=")]
    return [(t, (x[k + 1][0] if k + 1 < len(x) else end), w) for k, (t, w) in enumerate(x)]


# ------------------------------------------------------------------------------------------------ the checks: [(ok, name, detail)]
def angles(r, x, rows, sign, step, name="angle"):
    """rows: [(time, printed angle)]. The movement since the first one must be that of the shaft, within one step of the sensor, the
    2 decimals printed, and the movement in 2 ms (time of a reading)."""
    rows = [v for v in rows if v[0] >= 0]
    if len(rows) < 10:
        return [(False, name, "%d lines printed" % len(rows))]
    t0, a0 = rows[0]
    worst = max(((abs(a - a0 - sign * (r.at(t, "angle") - r.at(t0, "angle"))) - 0.002 * abs(r.at(t, "w")) if math.isfinite(a) else math.inf), t, a) for t, a in rows)
    limit = 2 * step + 0.011
    return [(worst[0] <= limit, name, "%d lines, largest error %.3g rad at %.2f s, limit %.3g" % (len(rows), worst[0], worst[1], limit))]


def sensor(r, x, sign=1, step=0.0, speed_error=0.1, settle=0.2):
    rows = [(t, float(a), float(v)) for t, (a, v) in r.find("^%s\t%s$" % (NUMBER, NUMBER))]
    out = angles(r, x, [v[:2] for v in rows], sign, step)
    for t1, t2, w in phases(x["steps"], x["run"]):
        if t2 - t1 < settle + 0.1:
            continue
        v = [v for t, _, v in rows if t1 + settle <= t <= t2 - 0.02]
        out.append(near("speed at %g rad/s" % w, sum(v) / len(v) if v else math.nan, sign * w, speed_error, " rad/s (mean)"))
    return out


def two_sensors(r, x):
    rows = [(t, float(a), float(b)) for t, (a, b) in r.find("^%s - %s$" % (NUMBER, NUMBER))]
    late = [(t - 0.2, a, b) for t, a, b in rows]  # read 200 ms before it is printed
    out = angles(r, x, [(t, a) for t, a, _ in late], 1, 0.00153, "angle of the first sensor") + \
        angles(r, x, [(t, b) for t, _, b in late], 1, 0.00153, "angle of the second sensor")
    apart = {round((b - a) / (2 * math.pi) % 1, 2) for _, a, b in rows}
    true = (r.cfg["mag_offset_2"] - r.cfg["mag_offset"]) % 1
    return out + [(apart == {round(true, 2)}, "value: each sensor on its bus", "zeros %s turn apart, must be %g" % (sorted(apart), true))]


def raw_range(r, x, values, within):
    last = r.lines[-1][1] if r.lines else ""
    got = dict((k.strip(), float(v)) for k, v in re.findall(r"([A-Za-z ]+):(-?\d+)", last))
    return [near("value: " + k, got.get(k, math.nan), v, within) for k, v in values.items()]


def duties(r, x, **values):
    out = [(bool(r.find("^Driver ready!")), "run: driver ready", "printed by the sketch")]
    return out + [near("value: duty cycle " + k[1].upper(), r.mean(0.1, x["run"], k), v, 0.002) for k, v in values.items()]


def currents(r, x, scale, error, phase_c=0):
    out = []
    rows = [(t, [float(v) for v in g]) for t, g in r.find("^" + "\t".join([NUMBER] * 4) + "$")]
    steps = [(t, [float(v) for v in s[6:].split(",")]) for t, s in x["steps"]]
    for k, (t, (a, b, c)) in enumerate(steps):
        seen = [v for u, v in rows if t + 0.01 <= u <= (steps[k + 1][0] if k + 1 < len(steps) else x["run"]) - 0.01]
        want = [a * scale, b * scale, c * scale * phase_c]
        magnitude = math.sqrt(a * a + (a + 2 * b) ** 2 / 3) * scale
        for name, i, v, e in [("phase A", 0, want[0], error), ("phase B", 1, want[1], error), ("phase C", 2, want[2], error), ("magnitude", 3, magnitude, 0.035 * magnitude + error)]:
            worst = max((s[i] for s in seen), key=lambda y: abs(y - v), default=math.nan)
            out.append(near("value: %s, %g %g %g A" % (name, a, b, c), worst, v, e))
    return out


def currents_follow_voltages(r, x, phases):
    """Sign and size of the normalised current of each phase against its normalised voltage."""
    got = {k: [(t, float(v)) for t, (v,) in r.find(r">%s:%s" % (re.escape(k), NUMBER))] for k in ("c.a", "c.b", "v.a", "v.b")}
    out = []
    for t1, t2, *signs in phases:
        for p, sign in zip("ab", signs):
            c, v = ([y for t, y in got[q + p] if t1 <= t <= t2] for q in ("c.", "v."))
            n = min(len(c), len(v))
            cv, cc, vv = (sum(a * b for a, b in zip(*y)) for y in ((c[:n], v[:n]), (c[:n], c[:n]), (v[:n], v[:n])))
            k = cv / math.sqrt(cc * vv) if n > 100 and cc * vv > 0 else math.nan
            out.append((k * sign > 0.9, "value: current %s, %g to %g s" % (p.upper(), t1, t2), "%d lines, correlation with the voltage %.3f, must be %s" % (
                n, k, "above 0.9" if sign > 0 else "below -0.9")))
    return out


def printed(r, x, **groups):
    """Each pattern on a line of its own, in this order."""
    out = []
    for name, patterns in groups.items():
        at, missing = 0, None
        for p in patterns:
            k = next((k for k in range(at, len(r.lines)) if re.search(p, r.lines[k][1])), None)
            if k is None:
                missing = p
                break
            at = k + 1
        out.append((missing is None, "command: " + name if name != "refused" else "value: wrong sensor direction reported",
                    "%d lines found" % len(patterns) if missing is None else "no line %r after the ones before it" % missing))
    return out


def motion(r, x, error, printed=(), speed=(), moves=()):
    out = [(bool(r.find(p)), "command: answer %s" % p.replace("\\", "").replace("?", ""), "printed by the sketch") for p in printed]
    out += [near("speed: %g to %g s" % (a, b), r.mean(a, b, "w"), w, error, " rad/s") for a, b, w in speed]
    return out + [near("angle: move from %g to %g s" % (a, b), r.at(b, "angle") - r.at(a, "angle"), d, error, " rad") for a, b, d in moves]


def steps(r, x, value, positions):
    out = []
    for t, n in positions:
        rows = [g for u, g in r.find("^%s\t%s$" % (NUMBER, NUMBER)) if u <= t]
        for name, v in zip(("attached variable", "getValue()"), rows[-1] if rows else ("nan", "nan")):
            out.append(near("value: %s after %d steps" % (name, n), float(v), n * value, 0.006))
    return out


def kv(r, x, at, low=0.9):
    out = []
    for t, volts in at:
        got = r.find("^%s$" % NUMBER, t - 0.002, t + 0.05)
        v = float(got[0][1][0]) if got else math.nan
        speed = r.mean(t - 0.1, t, "w")
        # the speed of the motor is a little lower than without friction: the KV printed must be that of this speed, and close to the true one
        out.append(near("value: speed / voltage at %g V" % volts, v, abs(speed) / volts / math.sqrt(3) * 30 / math.pi, 0.02 * v, " rpm/V"))
        out.append((low * r.cfg["kv"] <= v <= 1.02 * r.cfg["kv"], "value: KV at %g V" % volts, "%.5g rpm/V, motor %g" % (v, r.cfg["kv"])))
    return out


def pole_pairs(r, x, speeds):
    got = r.find(r"^Estimated PP : (-?\d+)")
    out = [(bool(got) and int(got[0][1][0]) == r.cfg["pp"], "value: pole pairs", "%s, motor %d" % (got[0][1][0] if got else "nothing printed", r.cfg["pp"]))]
    for a, b, volts in speeds:  # then the motor turns at the voltage asked
        out.append(near("speed at %g V" % volts, abs(r.mean(a, b, "w")), volts * r.cfg["kv"] * math.sqrt(3) * math.pi / 30, 0.1 * volts * 18.1, " rad/s"))
    return out


def offset_and_direction(r, x):
    true = run_suite.alignment_truth(r.cfg)
    d, z = r.find(r"motor\.sensor_direction=Direction::(\w+);"), r.find(r"motor\.zero_electric_angle=%s;" % NUMBER)
    zero = float(z[0][1][0]) if z else math.nan
    off = (zero - true["zero"] + math.pi) % (2 * math.pi) - math.pi
    return [(bool(d) and d[0][1][0] == true["direction"], "value: direction", "%s, must be %s" % (d[0][1][0] if d else "nothing printed", true["direction"])),
            near("value: zero electric angle, error", off, 0, 0.15, " rad"),
            near("speed at 2 V", r.mean(1.5, 2, "w"), 2 * r.cfg["kv"] * math.sqrt(3) * math.pi / 30, 3.7, " rad/s")]


def cogging(r, x, cogging, aligned=True):
    out = []
    means, devs = r.find(r"^Mean error \(alignment\): %s" % NUMBER), r.find(r"^Standard Deviation \(cogging\): %s" % NUMBER)
    for k, way in enumerate(("forward", "backward")):
        if k >= len(means) or k >= len(devs):
            out.append((False, "value: report, " + way, "not printed"))
            continue
        m, s = float(means[k][1][0]), float(devs[k][1][0])
        if aligned:
            out.append(near("value: alignment error, " + way, m, 0, 10, " deg"))
        out.append((cogging[0] <= s <= cogging[1], "value: cogging, " + way, "%.3g deg, must be from %g to %g" % (s, *cogging)))
        # the angles printed, and the movement of the motor between the first and the last one
        rows = [(u, float(g[1])) for u, g in r.find("^%s\t%s\t%s$" % ((NUMBER,) * 3), means[k - 1][0] + 0.1 if k else -1e9, means[k][0])]
        moved = (r.at(rows[-1][0], "angle") - r.at(rows[0][0], "angle")) * 180 / math.pi * r.cfg["pp"] if rows else 0
        out.append(near("angle read, " + way, rows[-1][1] - rows[0][1] if rows else math.nan, moved, 15, " deg"))
    return out + [(bool(r.find("^Complete")), "run: end of the sketch", "Complete")]


def characterise(r, x, current):
    out = []
    for name, key, factor, error, unit in (("resistance", r"Est\. R", 1, 0.1, " Ohm"), ("inductance d", r"Ld \[mH\]", 1000, 0.15, " mH"),
                                           ("inductance q", r"Lq \[mH\]", 1000, 0.15, " mH")):
        got = r.find("%s: %s" % (key, NUMBER))
        true = r.cfg["R" if factor == 1 else "L"] * factor
        out.append(near("value: " + name, float(got[-1][1][0]) if got else math.nan, true, error * true, unit))
    a, b, amps = current
    return out + [near("value: torque current", r.mean(a, b, "iq"), amps, 0.02, " A")]



CHECKS = {f.__name__: f for f in (sensor, two_sensors, raw_range, duties, currents, currents_follow_voltages, printed, motion, steps, kv, pole_pairs,
                                  offset_and_direction, cogging, characterise)}


def judge(case, d, code):
    """The checks of one run."""
    x = case["example"]
    want = {"frozen": 4}.get(x.get("ends"), 0)
    if code != want:
        return [(False, "run", "ended early, exit code %s" % code)]
    r = Run(d, case["cfg"])
    t = float(r.info["t_end"])
    return [(True, "run", "%.1f s" % t)] + CHECKS[x["check"]](r, x, **x.get("with") or {})
