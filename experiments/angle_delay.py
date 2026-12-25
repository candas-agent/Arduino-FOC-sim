#!/usr/bin/env python3
"""Runs sketches/angle_delay: torque per ampere against speed, with and without the advance of the voltage angle.

The motor (a 5065 outrunner, measured values) is held at an imposed speed that rises slowly from 0 to 6500 rpm. Needs a
library with FOCMotor::voltage_delay (branch claude/project-thread-q306va of candas-agent/Arduino-FOC) and the
Arduino-FOC-drivers library.   python3 experiments/angle_delay.py --lib ../Arduino-FOC --drivers ../Arduino-FOC-drivers
"""
import argparse, csv, json, os, subprocess, sys
from concurrent.futures import ThreadPoolExecutor
ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, os.path.join(ROOT, "suite"))
import build  # noqa: E402

RPM = 0.10471975512
MOTOR = {"pp": 7, "R": 0.030, "L": 14e-6, "kv": 294, "J": 8.2e-5, "tc": 0.016, "B": 0, "vbus": 25.2}
PINS = {"pin_en": 8, "pin_hall_a": 2, "pin_hall_b": 3, "pin_hall_c": 4, "pin_cs_a": 14, "pin_cs_b": 15, "pin_cs_c": 16}
BOARD = {"pwm": 20000, "rds": 0.002, "cs_gain": 0.010, "cs_mid": 1.65, "cs_vref": 3.3, "cs_latch": 1, "micros_us": 0.05,
         "sim_h": 5e-6, "model_div": 24, "rec_dt": 1e-3, "acc_dt": 0.01, "w_top": 6500 * RPM, "t_up": 1.0, "tsim": 1.05}
# loops: G4 = loopFOC + move() measured on a B-G431B-ESC1 (46.6 us), the readings to the new duties estimated at 36 us
LOOPS = {
    "loop": {"loop_us": 47, "calc_us": 36, "loop_jit": 0.15},           # free loop
    "isr": {"isr_div": 1, "calc_us": 36},                               # interrupt of the PWM timer, 20 kHz
}
KINDS = {"ideal": 0, "hall": 1, "smooth": 2, "observer": 3, "both": 4}
MODES = {"voltage": 0, "estimated": 1, "current": 2}


def build_all(lib, drivers, out):
    objs, failed = build.build_library(lib, out, os.cpu_count())
    if failed:
        sys.exit("build: %s" % json.dumps(failed, indent=1))
    exe = os.path.join(out, "angle_delay")
    err = build.build_example(lib, os.path.join(ROOT, "sketches", "angle_delay", "angle_delay.ino"), objs, exe, drivers=drivers,
                              driver_dirs=["encoders/smoothing", "encoders/MXLEMMING_observer"])
    if err:
        sys.exit(err)
    return exe


def run(exe, out, name, cfg, events=()):
    """One run. Returns a list of rows, one every 10 ms: rpm, id, iq, rms current, torque per ampere, angle error..."""
    d = os.path.join(out, name)
    os.makedirs(d, exist_ok=True)
    full = {**MOTOR, **PINS, **BOARD, **cfg}
    with open(os.path.join(d, "run.cfg"), "w") as f:
        f.write("".join("%s=%r\n" % kv for kv in full.items()) + "".join("@%g !%s\n" % e for e in events))
    r = subprocess.run([exe, os.path.join(d, "run.cfg"), d])
    if r.returncode:
        return []
    log = [ln.split(",") for ln in open(os.path.join(d, "serial.log")) if ln.count(",") == 6]
    rows = []
    for a, s in zip(csv.DictReader(open(os.path.join(d, "acc.csv"))), log):
        a = {k: float(v) for k, v in a.items()}
        i = max(a["i2"], 1e-9) ** 0.5
        rows.append({"t": a["t"], "rpm": a["w"] / RPM, "id": a["id"], "iq": a["iq"], "irms": i, "ipk": a["ipk"], "tpa": a["iq"] / i,
                     "err": float(s[1]), "err_max": float(s[2]), "hall_bad": int(s[3]), "uq": float(s[5]), "ud": float(s[6])})
    return rows


def at(rows, rpm, width=150):
    """Mean of the rows around this speed (while it rises)."""
    sel = [r for r in rows if abs(r["rpm"] - rpm) <= width]
    return {k: sum(r[k] for r in sel) / len(sel) for k in sel[0]} if sel else None


def run_many(exe, out, jobs):
    with ThreadPoolExecutor(os.cpu_count()) as ex:
        fut = {n: ex.submit(run, exe, out, n, *(j if isinstance(j, tuple) else (j,))) for n, j in jobs.items()}
        return {n: f.result() for n, f in fut.items()}


def table(res, speeds=(500, 1000, 2000, 3000, 4000, 5000, 6000, 6450)):
    print("%-44s" % "torque per ampere % / iq A / angle error deg" + "".join("%17d" % s for s in speeds))
    for n, rows in res.items():
        cells = [at(rows, s, 50 if s > 6400 else 150) for s in speeds]
        print("%-44s" % n + "".join("%7.0f/%5.1f/%4.0f" % (100 * c["tpa"], c["iq"], c["err"]) if c else "%17s" % "-" for c in cells))


def main():
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    p.add_argument("--lib", required=True)
    p.add_argument("--drivers", required=True)
    p.add_argument("--out", default=os.path.join(ROOT, "out", "angle_delay"))
    p.add_argument("--set", nargs="*", default=[], help="key=value for all the runs")
    a = p.parse_args()
    out = os.path.abspath(a.out)
    os.makedirs(out, exist_ok=True)
    exe = build_all(os.path.abspath(a.lib), os.path.abspath(a.drivers), out)
    extra = {k: float(v) for k, v in (s.split("=") for s in a.set)}
    jobs = {}
    for mode in MODES:
        for kind in KINDS:
            for loop in LOOPS:
                for adv in (0, 1):
                    delay = {"isr": 73e-6, "loop": 86e-6}[loop] if adv else 0
                    jobs["%s_%s_%s_%s" % (mode, kind, loop, "adv" if adv else "raw")] = {
                        **LOOPS[loop], "mode": MODES[mode], "kind": KINDS[kind], "delay": delay, **extra}
    res = run_many(exe, out, jobs)
    json.dump(res, open(os.path.join(out, "results.json"), "w"))
    table(res)


if __name__ == "__main__":
    main()
