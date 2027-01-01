#!/usr/bin/env python3
"""Tests of the test tool itself.

  1. measures on known signals (test_measures.py)
  2. motor model against hand formulas (model_check.cpp)
  3. reproducibility: the quick series twice on the same library, the second time with each run alone from power-up
     (suite/share.py), gives exactly the same files; none of its tests tests nothing (suite/idle.py)
  4. bug injection: the quick series must fail on every broken library copy of mutants.yaml
  5. broken builds and endless loops: the report says so, and the tests that can run still run
  6. end-to-end scenarios on a simulated STM32F103 (suite/phased.py --board): the motor turns, with a sensor of each kind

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


# hall sensors, encoder, SPI sensor and no sensor; these pass the fixed limits (docs/stm32.md)
BOARD_RUNS = ["phased/gimbal-hall-3pwm_cs-foc_current-cascade-sine-perfect-none",
              "phased/gimbal-encoder-3pwm_cs-foc_current-cascade-svpwm-perfect-none",
              "phased/gimbal-magnetic-3pwm_cs-foc_current-cascade-sine-perfect-none",
              "phased/gimbal-openloop-3pwm_cs-voltage-cascade-sine-slow_mcu-none"]
# (name, options of suite/phased.py, runs)
BOARDS = [("STM32F103", ["--board", "f103", "--low-side"], BOARD_RUNS),
          ("STM32F103 with 6PWM", ["--board", "f103", "--low-side", "--six-pwm"], ["phased/gimbal-hall-6pwm_cs-foc_current-cascade-sine-perfect-none"]),
          ("STM32F103, steppers and the other magnetic sensors", ["--board", "f103"], [
              "phased/nema17_load-magnetic-4pwm_cs-foc_current-cascade-sine-perfect-none",
              "phased/nema17_load-magnetic-2pwm-voltage-cascade_ff-sine-perfect-none",
              "phased/nema17_load-encoder-hybrid_cs-foc_current-cascade-sine-perfect-none",
              "phased/gimbal-magnetic_analog-3pwm_cs-foc_current-cascade-sine-perfect-none",
              "phased/gimbal_load-magnetic_i2c-3pwm-voltage-cascade_ff-sine-motor_values-none",
              "phased/gimbal_load-magnetic_pwm-3pwm-voltage-cascade_ff-svpwm-cogging-none"]),
          ("STM32F103, a hall wire that breaks", ["--stm32", "f103"], ["f103/gimbal-hall-3pwm_cs-foc_current-cascade-svpwm-cogging-sensor_loss"]),
          ("ESP32, low-side sense", ["--stm32", "espressif"], ["esp32/gimbal-hall-3pwm_cs-foc_current-cascade-sine-perfect-none"]),
          ("ESP32-C3 and C6, in-line sense", ["--stm32", "espressif"], ["esp32c3/gimbal-hall-3pwm_cs-foc_current-cascade-svpwm-cogging-sensor_loss",
                                                                        "esp32c6/gimbal-hall-6pwm_cs-foc_current-cascade-sine-perfect-none"]),
          ("B-G431B-ESC1", ["--board", "esc1"], ["phased/gimbal-hall-6pwm_cs_abc-foc_current-cascade-sine-perfect-none"])]


def step(title):
    print("\n== " + title, flush=True)


def suite(lib, out, extra=()):
    cmd = [sys.executable, os.path.join(ROOT, "suite", "run_suite.py"), "--lib", lib, "--out", out, "--plots", "none"]
    r = subprocess.run(cmd + list(extra), capture_output=True, text=True)
    print("   " + (r.stdout.strip().splitlines() or ["(no output)"])[-1])
    return r.returncode


def different_files(a, b):
    """The files of the runs that are not the same byte for byte in two outputs (the computing time apart)."""
    def files(out):
        top, found = os.path.join(out, "lib", "runs"), {}
        for d, _, names in os.walk(top):
            for n in names:
                with open(os.path.join(d, n), "rb") as f:
                    text = f.read()
                if n == "info.txt":
                    text = b"\n".join(x for x in text.split(b"\n") if not x.startswith(b"wall_s="))
                found[os.path.relpath(os.path.join(d, n), top)] = text
        return found
    x, y = files(a), files(b)
    return sorted(n for n in set(x) | set(y) if x.get(n) != y.get(n)) if x else ["no run"]


def measures_of(out):
    with open(os.path.join(out, "results.json")) as f:
        res = json.load(f)["results"]
    return {sid: a["measures"] for sid, a in res.items()}


def mutant(lib, out, name, file, old, new):
    """Copy of the library with one change; None if the text is not found exactly once."""
    d = os.path.join(out, "lib-" + name)
    shutil.rmtree(d, ignore_errors=True)
    shutil.copytree(lib, d)
    p = os.path.join(d, file)
    with open(p) as f:
        src = f.read()
    if src.count(old) != 1:
        print("   %s: the text to change is not found once in %s (library changed?)" % (name, file))
        return None
    with open(p, "w") as f:
        f.write(src.replace(old, new))
    return d


def broken_builds(lib, out):
    """Step 5. Returns the failures."""
    bad = []

    def check(ok, what):
        print("   %s: %s" % ("PASS" if ok else "FAIL", what))
        if not ok:
            bad.append(what)

    def verdicts(d):
        with open(os.path.join(d, "results.json")) as f:
            res = json.load(f)
        return res["verdicts"], res["results"]

    def play(name, *change):
        d, o = mutant(lib, out, name, *change), os.path.join(out, "broken-" + name)
        shutil.rmtree(o, ignore_errors=True)
        if d is None:
            bad.append("%s not applied" % name)
            return None
        rc = suite(d, o, ["--filter", "velocity_*"])
        if not os.path.exists(os.path.join(o, "summary.md")):
            bad.append("%s: no report" % name)
            return None
        v, r = verdicts(o)
        check(rc == 1, "%s: the suite fails" % name)
        return d, v, r, open(os.path.join(o, "summary.md")).read()

    got = play("no_build_all", "src/common/pid.cpp", "integral_prev = integral;", "integral_prev = integral")
    if got:
        _, v, _, rep = got
        check(all(x.get("no_build") for x in v.values()), "no_build_all: every test marked as not compiled")
        check("src/common/pid.cpp:" in rep and "error: " in rep, "no_build_all: compiler error in the report")
    got = play("no_build_hall", "src/sensors/HallSensor.cpp", "last_pulse_diff = pulse_diff;", "last_pulse_diff = pulse_dif;")
    if got:
        d, v, _, rep = got
        check(all(bool(x.get("no_build")) == ("hall" in i) for i, x in v.items()), "no_build_hall: only the hall tests")
        check(all(x["status"] == "pass" for i, x in v.items() if "hall" not in i), "no_build_hall: the others pass")
        o = os.path.join(out, "broken-phased")
        shutil.rmtree(o, ignore_errors=True)
        combo = "phased/gimbal-%s-3pwm_cs-foc_current-cascade-sine-perfect-none"
        subprocess.run([sys.executable, os.path.join(ROOT, "suite", "phased.py"), "--lib", d, "--strength", "2", "--out", o,
                        "--filter", ",".join(combo % x for x in ("hall", "encoder"))], capture_output=True)
        with open(os.path.join(o, "summary.json")) as f:
            s = json.load(f)
        check(set(s[combo % "hall"]["phases"].values()) == {"no build"}, "phased suite: no phase shown as passed")
        check(s[combo % "encoder"]["status"] == "pass", "phased suite: the encoder run passes")
    got = play("endless_loop", "src/common/base_classes/FOCMotor.cpp", "shaft_velocity = shaftVelocity(); ",
               "shaft_velocity = shaftVelocity(); { volatile bool stuck = shaft_velocity < -4.0f; while (stuck) {} }")
    if got:
        _, _, r, _ = got
        a = r["velocity_encoder/gimbal/step"]
        run = next((c["detail"] for c in a["health"] if c["name"] == "run"), "")
        check("frozen" in run and "phase p2 T-10" in run, "endless_loop: the report names the phase (%s)" % run)
        check(any(k.startswith("p1 ") for k in a["measures"]), "endless_loop: the phase before is still measured")
    return bad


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

    step("3. reproducibility (quick series twice, the second time each run alone)")
    lib = library.resolve(args.lib, os.path.join(ROOT, ".cache", "lib"))
    a, b = os.path.join(args.out, "repro1"), os.path.join(args.out, "repro2")
    rc = [suite(lib["path"], a, ["--no-reference"]), suite(lib["path"], b, ["--no-reference", "--alone"])]
    if rc != [0, 0]:
        failures.append("quick series does not pass on %s" % args.lib)
    elif measures_of(a) != measures_of(b) or different_files(a, b):
        failures.append("reproducibility")
        print("   FAIL: two runs gave different results: %s" % ", ".join(different_files(a, b)[:5]))
    else:
        print("   PASS: identical files")
    # the clock is free in loop() (docs/false-alarms.md): one reading more must not move a single number
    if "@" not in args.lib and not os.path.isdir(args.lib):
        c = os.path.join(args.out, "clock")
        suite(library.resolve(args.lib + "+harmless/clock_read_more", os.path.join(ROOT, ".cache", "lib"))["path"], c, ["--no-reference"])
        if measures_of(a) != measures_of(c) or different_files(a, c):
            failures.append("one more reading of the clock changes the results")
            print("   FAIL: one more reading of the clock changes %s" % ", ".join(different_files(a, c)[:5]))
        else:
            print("   PASS: identical files with one more reading of the clock in each loop")
    if subprocess.run([sys.executable, os.path.join(ROOT, "suite", "idle.py"), a]).returncode:
        failures.append("a test that tests nothing")

    if not args.skip_mutants:
        step("4. bug injection (the quick series must fail on each mutant)")
        with open(os.path.join(HERE, "mutants.yaml")) as f:
            mutants = yaml.safe_load(f)["mutants"]
        for m in mutants:
            d = mutant(lib["path"], args.out, m["name"], m["file"], m["old"], m["new"])
            if d is None:
                failures.append("mutant %s not applied" % m["name"])
                continue
            print(" - %s (%s):" % (m["name"], m["about"]))
            out = os.path.join(args.out, "mutant-" + m["name"])
            rc = suite(d, out)
            with open(os.path.join(out, "results.json")) as f:
                built = not any(v.get("no_build") for v in json.load(f)["verdicts"].values())
            if not built:
                print("   FAIL: the changed library does not compile")
                failures.append("mutant %s does not compile" % m["name"])
            elif rc == 1:
                print("   PASS: the suite failed, as it must")
            else:
                print("   FAIL: the suite did not see this bug")
                failures.append("mutant %s not detected" % m["name"])

    step("5. broken builds and endless loops")
    failures += broken_builds(lib["path"], args.out)

    step("6. a motor on a simulated STM32")
    for name, opts, runs in BOARDS:
        r = subprocess.run([sys.executable, os.path.join(ROOT, "suite", "phased.py"), "--lib", args.lib, *opts, "--no-reference",
                            "--out", os.path.join(args.out, "board-" + name), "--filter", ",".join(runs)], capture_output=True, text=True)
        print("   %s: %s" % (name, (r.stdout.strip().splitlines() or ["(no output)"])[-1]))
        if r.returncode:
            print(r.stdout[-2000:] + r.stderr[-2000:])
            failures.append("scenarios on a simulated " + name)

    print("\nself-tests: %s" % ("all passed" if not failures else "FAILED: " + ", ".join(failures)))
    return 1 if failures else 0


if __name__ == "__main__":
    sys.exit(main())
