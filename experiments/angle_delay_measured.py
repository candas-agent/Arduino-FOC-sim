#!/usr/bin/env python3
"""Sketch angle_delay with the times of loopFOC() measured on a B-G431B-ESC1 (foc-testbench docs/test-log.md 2026-12-26):
interrupt every PWM period (50 us) when loopFOC() fits, every 2 periods (100 us) otherwise.
python3 experiments/angle_delay_measured.py <Arduino-FOC> <Arduino-FOC-drivers> <output folder>
"""
import os, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import angle_delay as A  # noqa: E402

OUT = os.path.abspath(sys.argv[3])
os.makedirs(OUT, exist_ok=True)
exe = A.build_all(os.path.abspath(sys.argv[1]), os.path.abspath(sys.argv[2]), OUT)
# loopFOC(), mean [us], called from an interrupt, SVPWM, -Os
CALC = {("estimated", "smooth"): 29.3, ("current", "smooth"): 39.8, ("estimated", "observer"): 39.8,
        ("current", "observer"): 49.5, ("estimated", "both"): 52.4, ("current", "both"): 62.1}
base = {"t_up": 2, "tsim": 2.1}


def case(mode, kind, div, **k):
    calc = CALC[mode, kind]
    late = 50 * (1 + int(calc // 50))  # the new duties wait for the next period
    c = {**base, "mode": A.MODES[mode], "kind": A.KINDS[kind], "isr_div": div, "calc_us": calc, "observer_shift": div * 50e-6}
    if mode == "estimated":
        c["delay"] = (late + div * 25 - 2) * 1e-6
    return {**c, **k}


J = {}
for (mode, kind), calc in CALC.items():
    for div in (1, 2):
        if calc < 45 * div:
            J["%s %s, every %d us" % (mode, kind, 50 * div)] = case(mode, kind, div)
for sh in (50e-6, 75e-6):
    J["current both, every 100 us, shift %d" % round(sh * 1e6)] = case("current", "both", 2, observer_shift=sh)
for bw in (500, 1000, 2000):
    J["current both, every 100 us, bw %d" % bw] = case("current", "both", 2, bw=bw)
A.table(A.run_many(exe, OUT + "/m", J))

q = dict(t_up=1, t_shock=1.05, a_shock=3e5, w_after=6500 * A.RPM, tsim=2.2)
E = {}
for mode, kind in (("current", "both"), ("current", "smooth"), ("estimated", "smooth")):
    E["shock to 1000 rpm: %s %s, every 100 us" % (mode, kind)] = (case(mode, kind, 2, w_shock=1000 * A.RPM, **q), ())
    E["dead stop: %s %s, every 100 us" % (mode, kind)] = (case(mode, kind, 2, w_shock=0, **q), ())
E["hall wire cut at 5000 rpm: current both, every 100 us"] = (
    case("current", "both", 2, **{**q, "w_top": 5000 * A.RPM, "t_shock": 1.9, "w_shock": 5000 * A.RPM}), ((1.1, "hall_open=a"),))
for n, x in A.run_many(exe, OUT + "/e", E).items():
    r = [y for y in x if 1.04 <= y["t"] <= 1.3]
    end = x[-1]
    print("%-56s peak %3.0f A, lowest torque per ampere %4.0f %%, end: %5.0f rpm %4.0f %%" % (
        n, max(y["ipk"] for y in r), 100 * min(y["tpa"] for y in r), end["rpm"], 100 * end["tpa"]))
