#!/usr/bin/env python3
"""Phased suite: one scenario (tests/phased.yaml) played on generated combinations of motor, sensor, driver, torque
type, angle mode, modulation, variant and fault, with sketches/phased built for each motor, sensor and driver.

    python3 suite/phased.py                       # dev, compared with tests/reference/phased.json
    python3 suite/phased.py --list                # the combinations
    python3 suite/phased.py --lib pull/123
    python3 suite/phased.py --no-reference --save-reference tests/reference/phased.json
Report: out/phased/report.md (one line per run, the phases in columns).
"""
import argparse
import copy
import datetime
import fnmatch
import functools
import itertools
import json
import math
import os
import random
import re
import sys

import yaml

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import build  # noqa: E402
import measures  # noqa: E402
import report  # noqa: E402
import run_suite as rs  # noqa: E402
import split  # noqa: E402
import spread  # noqa: E402
import unchanged  # noqa: E402
import verdicts  # noqa: E402

ROOT = build.ROOT
TESTS = os.path.join(ROOT, "tests")
DEFAULT_REFERENCE = os.path.join(TESTS, "reference", "phased.json")
STM32_REFERENCE = os.path.join(TESTS, "reference", "stm32.json")  # --stm32
SPECIAL_REFERENCE = os.path.join(TESTS, "reference", "special.json")  # --special
LOW_SIDE_REFERENCE = os.path.join(TESTS, "reference", "low_side.json")  # the same with --low-side margin
SKETCH = "sketches/phased/phased.ino"
PHASES = ["prologue", "0 charac", "1 tune", "2 torque", "3 velocity", "4 angle", "5 ff", "6 limits", "7 fault",
          "8 endurance"]
BUILD = "computer"  # --build: "stm32" compiles the library as for a board (suite/build.py)
# --board, --stm32: a combination with a "board" plays the library with its own STM32 code, on this simulated processor
# (docs/stm32.md)
BOARDS = ["f103", "f446", "f746", "g431", "h723", "l476"]
MORE = ["f103c8", "f405", "f411", "g474", "f303"]  # other chips of the families of BOARDS, and the F3: by name only, no reference
M0 = ["f072", "g071"]  # Cortex-M0: the library has no low-side sense for them
GD32 = ["gd32f130"]  # a library version with GD32 code (docs/gd32.md): 6PWM and low-side sense only
ESP32 = ["esp32", "esp32s3", "esp32c3", "esp32c6", "esp32_ledc", "esp32_softdt"]  # the library's own ESP32 code (docs/esp32.md)
ESC1 = "esc1"  # B-G431B-ESC1: always 6PWM, low-side sense of the three phases through the op-amps of its STM32G431
ESC1_MV_PER_A = 0.003 * 64 / 7 * 1000  # shunt x gain, resistors included (sketches/targeted_stm32_adc)
ESC1_ZERO = 16 * 3.3 / 22 / (1 / 1.5 + 1 / 22 + 1 / 2.2)  # [V] at the ADC without current
ESC1_ALIGN = 0.8  # [A]
BOARD_PWM = 25000  # [Hz] of the STM32 code of the library when the program sets none
BOARD_PWM_STEPS = 1280  # of the slowest one, the F103: 64 MHz / (2 x 25 kHz)
OBSERVER_MARGIN = 2.5  # faster()
ENDURANCE = 0.0  # --endurance: seconds of phase 8 (0: not played)
BOARD_TIM2 = False  # --tim2
LOW_SIDE = None  # --low-side: "margin" or "no-margin"
MODULATION = {"sine": 0, "svpwm": 1, "trap120": 2, "trap150": 3}  # FOCModulationType
TORQUE = {"voltage": 0, "dc_current": 1, "foc_current": 2, "estimated_current": 3}
ADC_RANGE = 5.0  # [V] of the simulated ADC (cs_vref of sim/hal.cpp), whatever its number of bits
FREE_PHASES = ("P6 limited step", "P6 move end", "open loop", "(mean)", "P5 ff ramp speed")
CTRL = {"torque": 0, "velocity": 1, "angle": 2, "velocity_openloop": 3, "angle_openloop": 4, "angle_nocascade": 5}
HALLS = ("hall", "hall_smooth")  # hall_smooth: the same hall sensor behind the SmoothingSensor (Arduino-FOC-drivers)
ALIGNED = HALLS + ("encoder", "magnetic", "magnetic_i2c", "magnetic_analog", "magnetic_pwm")  # sensors initFOC() aligns
SENSOR_DEFINE = {"hall": ("SENSOR_HALL", 1), "hall_smooth": ("SENSOR_HALL", 1), "encoder": ("SENSOR_ENCODER", 2048), "magnetic": ("SENSOR_MAGNETIC", 1),
                 "magnetic_i2c": ("SENSOR_MAGNETIC_I2C", 1), "magnetic_analog": ("SENSOR_MAGNETIC_ANALOG", 1),
                 "magnetic_pwm": ("SENSOR_MAGNETIC_PWM", 1),
                 "observer": ("SENSOR_OBSERVER", 1), "openloop": ("SENSOR_NONE", 1)}


def load(name):
    with open(os.path.join(TESTS, name)) as f:
        return yaml.safe_load(f)


@functools.lru_cache(maxsize=None)
def _defaults():
    return load("scenarios.yaml")["defaults"]


def defaults():
    """The default settings of a scenario (a copy). The file is read once: twice per run took 85 s for the suite."""
    return copy.deepcopy(_defaults())


# ------------------------------------------------------------------------------------------------ combinations
def is_stepper(motors, m):
    return bool(motors[m]["model"].get("stepper"))


def cs_phases(c):
    """The phases with a current sensor: "" (none), "ab" (<driver>_cs), or the end of <driver>_cs_ac, _cs_bc, _cs_abc."""
    _, cs, phases = c["driver"].partition("_cs")
    return (phases.strip("_") or "ab") if cs else ""


def has_cs(c):
    return bool(cs_phases(c))


def is_hybrid(c):
    """Stepper with its two coils on the three legs of a 3PWM driver (HybridStepperMotor)."""
    return c.get("driver", "").startswith("hybrid")


def valid(c, motors, variants, cfgv):
    """Constraints between the values of a (partial) combination."""
    g = c.get
    if g("motor") and g("driver"):
        if is_stepper(motors, g("motor")) != (g("driver") in ("2pwm", "4pwm", "4pwm_cs") or is_hybrid(c)):
            return False
    if g("motor") and g("sensor") and is_stepper(motors, g("motor")) and g("sensor") in HALLS + ("observer",):
        return False
    if g("sensor") == "observer" and g("driver") and g("driver") != "3pwm_cs":
        return False
    if g("torque") in ("dc_current", "foc_current") and g("driver") and not has_cs(c):
        return False
    if g("modulation") and g("modulation") != "sine" and g("motor") and is_stepper(motors, g("motor")) and \
            not is_hybrid(c):
        return False  # a stepper has no modulation choice, except on a 3PWM driver
    if g("sensor") == "observer" and g("variant") == "motor_values":
        return False  # the observer with wrong motor values: a user error, not a library test
    if g("torque") == "estimated_current" and g("variant") in ("motor_values", "dead_time"):
        return False  # open-loop current estimate with a wrong R / a voltage lost in the dead time: wrong by design
    if g("sensor") == "openloop" and g("torque") == "voltage" and g("motor") and motors[g("motor")]["model"]["R"] < 1:
        return False  # voltage open loop on a low-R motor (hub, drone): the open-loop voltage is a stall current
    if g("torque") == "voltage" and g("variant") == "dead_time" and g("motor") and \
            motors[g("motor")]["model"]["R"] < 1:
        return False  # voltage mode, no current feedback: the dead time loses a voltage worth amps on a low-R motor
    if g("sensor") == "hall" and g("angle") == "nocascade":
        return False  # usage: the no-cascade PD damps only with the velocity, which a hall sensor gives late, held
        # or zero between edges (6 per electrical turn): the angle hunts by +-1 rad whatever the gains
    if g("sensor") in ("openloop", "observer") and g("angle") and g("angle") != "cascade":
        return False  # no angle mode to choose (open loop: angle_openloop; observer: no angle phase)
    if g("fault") == "sensor_loss" and g("sensor") and g("sensor") not in HALLS:
        return False
    v = g("variant")
    if v:
        spec = variants.get(v) or cfgv.get(v)
        need = spec.get("needs")
        if need in ("pin_hall_a", "hall") and g("sensor") and g("sensor") not in HALLS:
            return False
        if need in ("pin_cs_a", "cs") and g("driver") and not has_cs(c):
            return False
        mods = spec.get("models")
        if mods and g("motor") and ("stepper" if is_stepper(motors, g("motor")) else "three_phase") not in mods:
            return False
    return True


def pairwise(axes, ok, seed, strength=2, done=()):
    """Greedy t-way covering (strength 2 = all pairs, 3 = all triples): combinations (dicts) until every valid
    set of `strength` values of different axes is in one of them. A set that no valid full combination can hold
    is dropped after a few tries. `done`: combinations already chosen (their sets count as covered)."""
    names = list(axes)
    order = {n: i for i, n in enumerate(names)}
    rnd = random.Random(seed)
    t = min(strength, len(names))

    def key(items):
        return tuple(sorted(items, key=lambda x: order[x[0]]))

    todo = set()
    for sub in itertools.combinations(names, t):
        for vals in itertools.product(*(axes[n] for n in sub)):
            d = dict(zip(sub, vals))
            if ok(d):
                todo.add(key(d.items()))
    out, misses = [], {}

    def tuples(c):
        return {key(x) for x in itertools.combinations(c.items(), t)}

    for c in done:
        todo -= tuples({n: c[n] for n in names})

    def gain_of(c, n, v):
        # uncovered sets made of n=v and t-1 values already chosen
        return sum(key(x + ((n, v),)) in todo for x in itertools.combinations(c.items(), t - 1))

    while todo:
        best, gain = None, -1
        ordered = sorted(todo)  # sorted again only when a set leaves todo: this was 80 % of the time
        for _ in range(400 if t <= 2 else 60):
            # start from an uncovered set, fill the other axes at random (valid only)
            if not todo:
                break
            first = rnd.choice(ordered)
            c = dict(first)
            for n in rnd.sample(names, len(names)):
                if n in c:
                    continue
                opts = [v for v in axes[n] if ok(dict(c, **{n: v}))]
                if not opts:
                    break
                # prefer the value covering most uncovered sets with what is chosen
                rnd.shuffle(opts)
                c[n] = max(opts, key=lambda v: gain_of(c, n, v))
            if len(c) < len(names) or not ok(c):
                misses[first] = misses.get(first, 0) + 1
                if misses[first] >= 20:
                    todo.discard(first)
                    ordered = sorted(todo)
                continue
            g = len(tuples(c) & todo)
            if g > gain:
                best, gain = c, g
        if best is None or gain <= 0:
            if not todo:
                break
            continue
        out.append(best)
        todo -= tuples(best)
    return out


# ------------------------------------------------------------------------------------------------ gains
def kt(model):
    """Torque per amp of the simulated motor [Nm/A] (model/plant.cpp: psi = 1 / (kv sqrt3 0.1047) / pp)."""
    if model.get("stepper"):
        return model["kt"]
    return 1.5 / (model["kv"] * math.sqrt(3) * 0.104719755)


def gains(model, mp, torque):
    """Gains from the motor values (design choice): current loop from R, L and its bandwidth (as
    tuneCurrentController); velocity PI from J, B and the torque constant for a velocity bandwidth; angle P a quarter
    of it (cascade), or a PD on the torque (no cascade). Voltage torque mode: torque per volt = kt / R."""
    R, L, J, B = model["R"], model.get("L", 2e-3), model["J"], model["B"]
    wc = 2 * math.pi * mp["bw_current"]
    k = kt(model) / (R if torque == "voltage" else 1.0)
    if torque == "voltage":
        # voltage mode: the back-emf acts as a viscous friction kt ke / R (ke = kt for a stepper, 2/3 kt for a
        # three-phase motor, q-axis amplitude); on the hub motor it is 300 times the mechanical B
        ke = kt(model) if model.get("stepper") else kt(model) / 1.5
        B = B + kt(model) * ke / R
    wv = mp["w_velocity"]
    # PI: the zero cancels the plant pole B / J; at least a quarter of the bandwidth
    vp = J * wv / k
    vi = max(vp * wv / 4, B * wv / k)
    wn = wv / 3
    # no cascade (PD on the torque, no integral): stiff enough that the friction and detent torques leave less than
    # 0.05 rad of error (hall: the sensor resolution, see make()); the D gives a damping of 0.7 at the resulting natural frequency
    np_ = max(J * wn * wn / k, (model.get("tc", 0) + model.get("det", 0)) / k / mp.get("nc_error", 0.05))
    wn = math.sqrt(np_ * k / J)
    return {"CUR_P": L * wc, "CUR_I": R * wc, "CUR_TF": 1 / (wc * 5), "VEL_P": vp, "VEL_I": vi,
            "VEL_TF": 1 / (5 * wv), "ANGLE_P": wv / 4, "NC_P": np_, "NC_D": 2 * 0.7 * J * wn / k}


def num(x):
    return "%.6g" % x


# ------------------------------------------------------------------------------------------------ scenario
def low_side_limit(c, spec, pwm):
    """Highest duty cycle that leaves the low side on until the last conversion (docs/faults.md#low-side), 1 % in hand."""
    m = spec["low_side"]
    return 1 - 2 * pwm * ((len(cs_phases(c)) - 1) * m["ls_tconv"] + m["ls_tsamp"]) - 0.01


def low_side(c):
    """--low-side: the run has a low-side current sense (three phase motor with a current sense)."""
    return bool(c.get("low_side", LOW_SIDE)) and c["driver"].startswith("3pwm") and has_cs(c)


def known_as(sid, match):
    """Is a known bug of tests/phased.yaml about this run? The same ones for the runs of --stm32 (f103/... for phased/...)."""
    name = "phased/" + sid.split("/", 1)[1]
    return any(fnmatch.fnmatch(x, match) for x in (name, re.sub("-6pwm(_sw)?", "-3pwm", name)))


def on_stm32(spec, cs, which, motors, variants):
    """The runs of --stm32: those chosen in tests/phased.yaml on the boards of `which`, comma separated: names, "all", or
    "shared": each run on one board only, a change of the code common to every STM32. "espressif": those chosen for the ESP32."""
    lists = spec["stm32"]
    found = {tag_of(c): c for c in cs}
    chosen = spec["espressif"]
    for tag in {tag for tags in list(lists.values()) + list(chosen.values()) for tag in tags} - set(found):  # not one of the generic board
        c = dict(zip(("motor", "sensor", "driver", "torque", "angle", "modulation", "variant", "fault"), tag.split("-")))
        if tag_of(c) != tag or c["fault"] not in ["none"] + spec["axes"]["fault"] or c["variant"] not in {**variants, **spec["config_variants"]} or not valid(c, motors, variants, spec["config_variants"]):
            raise SystemExit("tests/phased.yaml, stm32: %s is not a possible run" % tag)
        found[tag] = c

    def runs(name, lists=lists):
        return sorted((found[x] for x in lists[name]), key=lambda c: (c["motor"], c["sensor"], tag_of(c)))
    three = [dict(c, low_side=name == "low_side") for name in ("low_side", "inline") for c in runs(name)]
    coils = [dict(c, low_side=name == "magnetic_low_side") for name in ("stepper", "magnetic", "magnetic_low_side") for c in runs(name)]
    six = [as_six(dict(c, low_side=True)) for c in runs("six_pwm")]
    faults = [dict(c, low_side=name == "faults_low_side") for name in ("faults_low_side", "faults_inline") for c in runs(name)] + \
        [as_six(dict(c, low_side=True)) for c in runs("faults_six_pwm")]
    # these two on one processor only
    own = {ESC1: [as_six(c, board=ESC1) for name in ("esc1", "faults_esc1") for c in runs(name)],
           "f103": [as_six(dict(c, low_side=False), "software") for c in runs("six_pwm_software")]}
    out = []
    for b in which.split(","):
        if b not in BOARDS + MORE + M0 + GD32 + ESP32 + [ESC1, "all", "shared", "espressif"]:
            raise SystemExit("--stm32: %s is none of all, shared, espressif, %s" % (b, ", ".join(BOARDS + MORE + M0 + GD32 + ESP32 + [ESC1])))
        for some in (three, six, coils, faults):
            for k, c in enumerate(some):  # shared: every board gets some of each
                for board in BOARDS if b == "all" else [BOARDS[k % len(BOARDS)]] if b == "shared" else [b] if b in BOARDS else []:
                    out.append(dict(c, board=board, group=board))
        if b in MORE:  # by its name only, no reference. The library has no low-side sense for the F3
            out += [dict(c, board=b, group=b) for c in three + six + coils + faults if b != "f303" or not c["low_side"]]
            out += [dict(as_six(dict(c, low_side=False)), board=b, group=b) for c in runs("six_pwm") if b == "f303"]
        if b in M0:  # by its name only, no reference: everything but the low-side sense, the 6PWM driver with an in-line one
            some = [c for c in three + coils + faults if not c["low_side"]] + [as_six(dict(c, low_side=False)) for c in runs("six_pwm")]
            out += [dict(c, board=b, group=b) for c in some]
        if b in GD32:  # by its name only too. The PWM and I2C sensors do not work with its Arduino core
            some = six + faults + [as_six(dict(c, low_side=True)) for c in three if on_six(c, motors, b)]
            out += [dict(c, board=b, group=b) for c in some if "six" in c and c["sensor"] not in ("magnetic_i2c", "magnetic_pwm")]
        if b in ESP32:  # the same; LEDC: no low-side sense, and its 6PWM is not ready (docs/known-bugs.yaml)
            ledc = b in ("esp32_ledc", "esp32c3")
            some = [c for c in three + coils + faults if not (c["low_side"] and ledc)] + ([] if ledc else six)
            if b == "esp32c6":  # its low-side sense is wrong at 25 kHz (docs/known-bugs.yaml): the 6PWM driver with an in-line one
                some = [c for c in some if "six" not in c] + [as_six(dict(c, low_side=False)) for c in runs("six_pwm")]
            out += [dict(c, board=b, group=b) for c in some]
        if b == "espressif":  # lists named <board>[_low_side | _six_pwm | _six_pwm_inline]
            for name in chosen:
                board = max((x for x in ESP32 if name.startswith(x)), key=len)
                kind = name[len(board):]
                for c in runs(name, chosen):
                    c = dict(c, low_side=kind in ("_low_side", "_six_pwm"), board=board, group=board)
                    out.append(as_six(c) if kind.startswith("_six_pwm") else c)
        for board in own:
            if b in (board, "all", "shared"):
                out += [dict(c, board=board, group=board) for c in own[board]]
    return [c for k, c in enumerate(out) if c not in out[:k]]


def tag_of(c):
    driver = c["driver"].replace("3pwm", {"hardware": "6pwm", "software": "6pwm_sw"}[c["six"]]) if "six" in c else c["driver"]
    return "-".join([c["motor"], c["sensor"], driver, c["torque"], c["angle"], c["modulation"], c["variant"], c["fault"]])


def dead_time_loss(m, vbus, pwm):
    """Voltage [V] that the dead time of a board (model keys m) takes from phase A driven against B and C (current sense
    alignment): each leg loses dead time x PWM frequency x bus, with the sign of its current, so twice in the path."""
    return 2 * (m.get("td", 0) + m.get("tsw", 0)) * pwm * vbus


def faster(speed, lost, model):
    """How many times faster an observer run with the dead time in the timer has to turn: at its lowest speed, the back-emf of a phase
    must be OBSERVER_MARGIN times what the dead time takes from it (first harmonic of the loss of one leg, half of `lost`)."""
    bemf = speed / (model["kv"] * math.sqrt(3) * 0.104719755)
    return max(1, math.ceil(OBSERVER_MARGIN * 4 / math.pi * lost / 2 / bemf))


def build_key(c):
    # the dead time variant has its own alignment voltage (make)
    return "phased_%s_%s_%s%s%s" % (c["motor"], c["sensor"], c["driver"], ("_dead_time" if c["variant"] == "dead_time" else "") + ("_32" if c.get("group") == "endurance" else ""),
                                    "_%s%s%s%s" % (c["board"], "_tim2" if BOARD_TIM2 else "", "_6pwm_" + c["six"] if "six" in c else "", "_ls" if low_side(c) else "") if "board" in c else "")


def on_board(c, motors):
    """The combinations that --board can play: what is on its pins (sim/stm32/board/motor_link.h)."""
    if is_stepper(motors, c["motor"]) and (BOARD_TIM2 or c["modulation"] == "trap120"):
        return False  # no four outputs of TIM2 on these pins; hybrid stepper with one leg off: the model has no such state
    return c["variant"] not in ("adc_10bit", "adc_16bit")


def as_six(c, how="hardware", board=None):
    """The combination c with a 6PWM driver; board: None keeps its own."""
    c = dict(c, six=how, **({"board": board} if board else {}))
    if c.get("board") == ESC1:
        c.update(driver="3pwm_cs_abc", low_side=True)
    return c


def on_six(c, motors, board):
    """Those of on_board() for a 6PWM driver: its dead time is always there, with the limits of the variant dead_time (valid)."""
    if is_stepper(motors, c["motor"]) or c["torque"] == "estimated_current" or c["torque"] == "voltage" and motors[c["motor"]]["model"]["R"] < 1:
        return False
    # B-G431B-ESC1: the hall sensors or the encoder on its three pins, no SPI
    return on_board(c, motors) and (board != ESC1 or has_cs(c) and not c["sensor"].startswith("magnetic"))


def make(c, cfgs, motors, variants, spec, start_phase=0, drive="code", phase0=False):
    """Scenario of one combination (dict in the format of run_suite: cfg, commands, phases...)."""
    special = spec["special"].get(c.get("group")) or {}  # --special: these runs may play some phases only
    only = special.get("phases")
    phase0 = phase0 or "0 charac" in (only or ())
    endurance = special.get("seconds") or ENDURANCE
    mname = c["motor"]
    model = dict(motors[mname]["model"])
    mp = dict(spec["motors"][mname])
    # current loop bandwidth at most a tenth of the loop rate (slow MCU variant: 2.5 kHz loop -> 250 Hz)
    if c.get("board") == ESC1:
        mp["cs_mv_per_a"] = ESC1_MV_PER_A / 0.66
        # made for 40 A: one step of the ADC is 29 mA, and dev finds its zero 1.25 steps wrong. The library looks for a current twice
        # the two others: with less than 0.8 A in one phase (ESC1_ALIGN) these errors hide it, and it refuses to start
        mp["align_v"] = max(mp["align_v"], round(1.5 * model["R"] * ESC1_ALIGN, 3))
    var = variants.get(c["variant"]) or cfgs.get(c["variant"]) or {}
    loop_us = var.get("settings", {}).get("loop_us", defaults()["loop_us"])
    if c["variant"] == "dead_time":  # a motor can have its own dead time (tests/phased.yaml)
        var = dict(var, model=dict(var["model"], **mp.get("dead_time", {})))
    lost = dead_time_loss(var.get("model", {}), model["vbus"], mp.get("pwm", defaults()["pwm"]))
    if "six" in c:  # the timer makes the dead time, not a driver chip: dead_zone of the program
        dead_zone = mp.get("dead_zone", spec["dead_zone"])
        if "td" in var.get("model", {}):
            var = dict(var, model=dict(var["model"], td=0))
        lost = 2 * (dead_zone + var.get("model", {}).get("tsw", 0) * BOARD_PWM) * model["vbus"]
        if c["sensor"] == "observer":  # does not know this loss: needs a back-emf well above it
            mp["speeds"] = [v * faster(mp["speeds"][0], lost, model) for v in mp["speeds"]]
    if lost and not model.get("stepper"):  # as a user would: raised until the alignments get a current
        mp["align_v"] = float(num(mp["align_v"] + lost))
    mp["bw_current"] = min(mp["bw_current"], 1e6 / loop_us / 10)
    if c["sensor"] == "hall":
        # the no-cascade PD stiffness is set by the friction error allowed: a hall sensor cannot resolve better
        # than its sector (6 per electrical turn), and a stiffer PD on its late velocity oscillates
        mp["nc_error"] = 2 * math.pi / (6 * model["pp"])
    stepper = bool(model.get("stepper"))
    cs = has_cs(c)
    sensor = c["sensor"]
    torque = c["torque"]
    g0 = gains(model, mp, "voltage")
    gt = gains(model, mp, torque)
    defines = {"POLE_PAIRS": model["pp"], "SUPPLY_V": model["vbus"], "ALIGN_V": mp["align_v"],
               "VOLTAGE_LIMIT": mp["voltage_limit"], "CURRENT_LIMIT": mp["current_limit"], "VELOCITY_LIMIT": 1000}
    for k in ("CUR_P", "CUR_I", "CUR_TF", "VEL_P", "VEL_I", "VEL_TF", "ANGLE_P"):
        defines[k] = num(g0[k])
    defines[SENSOR_DEFINE[sensor][0]] = SENSOR_DEFINE[sensor][1]
    if sensor == "hall_smooth":
        defines["SENSOR_SMOOTHING"] = 1
    if sensor == "observer":  # motor values in the constructor (see the sketch)
        defines.update(MOTOR_R=num(model["R"]), MOTOR_KV=num(model["kv"]), MOTOR_L=num(model.get("L", 2e-3)))
    defines["DRIVER_" + ("6PWM" if "six" in c else c["driver"].split("_")[0].upper())] = 1
    if "six" in c:
        defines["DEAD_ZONE"] = num(dead_zone)
        if c["six"] == "software":
            defines["DRIVER_6PWM_SOFTWARE"] = 1
    if stepper:
        defines["MOTOR_STEPPER"] = 1
    if cs:
        defines["CS_MV_PER_A"] = mp["cs_mv_per_a"]
        if cs_phases(c) != "ab":
            defines["CS_PHASES_" + cs_phases(c).upper()] = 1
        if low_side(c):
            defines["CS_LOW_SIDE"] = 1
            if LOW_SIDE != "no-margin":
                defines["DRIVER_LIMIT"] = num(model["vbus"] * low_side_limit(c, spec, mp.get("pwm", defaults()["pwm"])))
    wiring = {"pin_en_a": 8, "pin_en_b": 7, "pin_en_c": 12}  # one enable per phase (Trapezoid_120 floats one)
    if c["driver"] == "2pwm":
        wiring = {"pin_en": 17, "pin_en2": 18, "pin_dir_a": 4, "pin_dir_b": 12}
    if sensor in HALLS:
        wiring.update(pin_hall_a=2, pin_hall_b=3, pin_hall_c=4)
    if sensor == "encoder":
        wiring.update(pin_enc_a=2, pin_enc_b=3, pin_enc_i=15)
        model["ppr"] = 2048
    if cs:
        wiring.update({"pin_cs_" + p: {"a": 14, "b": 16, "c": 17}[p] for p in cs_phases(c)})
        wiring["cs_gain"] = mp["cs_mv_per_a"] / 1000.0
        if "board" in c:  # an ADC of 3.3 V instead of 5 V: same range and same step in amps
            defines["CS_MV_PER_A"] = num(mp["cs_mv_per_a"] * 0.66)
            wiring.update(cs_gain=mp["cs_mv_per_a"] * 0.66 / 1000, cs_mid=1.65, cs_vref=3.3)
        if c.get("board") == ESC1:  # the op-amps read the current with the other sign (sketches/phased)
            wiring.update(cs_gain=-ESC1_MV_PER_A / 1000, cs_mid=ESC1_ZERO)
    if "board" in c and BOARD_TIM2:
        defines["BOARD_TIM2"] = 1
    if sensor == "magnetic_i2c":
        wiring["i2c_chip"] = 1  # AS5600
    if sensor == "magnetic_analog":
        wiring["pin_mag_analog"] = 15
    if sensor == "magnetic_pwm":
        wiring.update(pin_mag_pwm=2, mp_freq=919.5)  # 4351 clocks: as in tests/examples.yaml

    cmds, phases = [], []   # (t, line); measured phases (run_suite format)
    extra = []              # checks of this suite: (kind, phase, t0, t1, params)
    marks = {}              # phase name -> start time
    t = [0.0]
    step = mp["step"]
    commander = drive == "commander"

    def say(line, at=None):
        """A script line, or its Commander command in the commander drive (lines without one stay script)."""
        tt = t[0] if at is None else at
        if commander:
            w = line.split()
            m = {"ctrl": "MC%s", "torque": "MT%s", "target": "M%s", "tune": "MFC%s", "charac": "MFP%s"}
            if w[0] in m:
                cmds.append((tt, m[w[0]] % w[1]))
                if w[0] == "tune":
                    for q in ("MQP", "MQI", "MDP", "MDI"):
                        cmds.append((tt, q))
                return
            if w[0] == "rl":
                cmds.extend([(tt, "MR" + w[1]), (tt, "MI" + w[2]), (tt, "MK" + w[3])])
                return
            if w[0] == "lim":
                cmds.append((tt, "ML%s%s" % (w[1].upper(), w[2])))
                return
            if w[0] == "pid":
                cmds.append((tt, "M%s%s" % (w[1].upper(), w[2])))
                return
        cmds.append((tt, "%" + line))

    def sim(line, at=None):
        cmds.append((t[0] if at is None else at, "!" + line))

    def measure(q, target, label, delta=None, settle_from=None, at=None):
        p = {"t": t[0] if at is None else at, "quantity": q, "target": target, "label": label}
        if delta is not None:
            p["delta"] = delta
        if settle_from is not None:
            p["settle_from"] = settle_from
        phases.append(p)

    def hall_iq(target, ph, dur):
        # hall sensors at rest (rotor held by the load): the library's angle is that of the last edge, so the field is
        # up to one sector (60 electrical deg) off the rotor and the true torque current is target x cos(error), from
        # 0.5 x target, depending on where the rotor stops (seen 19-20/12: 0.865 A for 1 A on the hub after
        # characteriseMotor moved the rotor). Judged on the mean over the second half, between cos 60 deg and 1.05 x
        if sensor in HALLS and target:
            extra.append(("iq_range", ph, t[0] + dur / 2, t[0] + dur, {"target": target}))

    def begin(name):
        marks[name] = t[0]

    def wait(s):
        t[0] = round(t[0] + s, 6)

    want = lambda n: start_phase <= PHASES.index(n) and (not only or n in only)  # noqa: E731
    v1, v2, vslow, vhi = mp["speeds"]
    # hall: the speed hunts between edges (creeps at 0, sticks and slips at low speed): mean speeds judged within
    # half the motor's settling band at least. SmoothingSensor (hall_smooth) only extrapolates between edges: near 0
    # the same +-1 rad/s hunt as the plain hall sensor (checked 19/12 on hub: same with phase_correction 0)
    floor = 0.5 * mp["band"] if sensor in HALLS else 0.0
    if torque == "voltage" and mp.get("voltage_speed_scale"):
        # voltage mode on a stepper: the q voltage is capped at current_limit x R (+ back-emf estimate) and the
        # coil inductance (w L comparable to R at a few rad/s) eats it: slower targets
        v1, v2, vslow, vhi = (v * mp["voltage_speed_scale"] for v in (v1, v2, vslow, vhi))
    R, L = model["R"], model.get("L", 2e-3)
    # stepper: the KV for which StepperMotor::estimateBEMF (vel / (KV sqrt2) / rpm_to_rads) gives the model's back-emf
    # amplitude kt * w (KV 0 would divide by zero in estimated_current)
    KV = model["kv"] if not stepper else 1 / (model["kt"] * math.sqrt(2) * 0.104719755)
    if commander:
        cmds.append((0.0, "#6"))  # 6 decimals in the Commander replies (gains read back)
    wait(0.1)  # a few loops first: tuneCurrentController refuses a bandwidth above half the measured loop rate
    if sensor == "observer":  # prologue of the sensorless run: open loop spin-up, then the loop closes at speed
        begin("prologue")
        # the observer needs R, L and KV; open loop at the current limit (foc_current), as the observer example
        say("rl %s %s %s" % (num(R), num(L), num(KV)))
        say("torque %d" % TORQUE["foc_current"])
        say("lim u %s" % num(mp["voltage_limit"]))
        n = 20
        for k in range(1, n + 1):
            say("target %s" % num(v1 * k / n), at=round(0.05 * k, 6))
        wait(0.05 * n + step)
        say("ctrl %d" % CTRL["velocity"])
        gfc = gains(model, mp, "foc_current")
        say("pid vp %s" % num(gfc["VEL_P"]))
        say("pid vi %s" % num(gfc["VEL_I"]))
        measure("speed", v1, "prologue loop closed")
        wait(step)
    if phase0 and want("0 charac") and cs:
        begin("0 charac")
        say("charac %s" % num(mp["align_v"]))
        say("tune %s" % num(mp["bw_current"]))
        extra.append(("charac", "0 charac", t[0], None, {"R": R, "L": L, "bw": mp["bw_current"]}))
        wait(30.0)
    if want("1 tune"):
        begin("1 tune")
        say("rl %s %s %s" % (num(R), num(L), num(KV)))
        say("tune %s" % num(mp["bw_current"]))
        extra.append(("gains", "1 tune", t[0], None, {"P": L * 2 * math.pi * mp["bw_current"],
                                                      "I": R * 2 * math.pi * mp["bw_current"]}))
        wait(0.1)
        if cs and sensor not in ("openloop", "observer"):
            sim("load=%s" % num(mp["hold"]))
            say("ctrl %d" % CTRL["torque"])
            say("torque %d" % TORQUE["foc_current"])
            wait(0.05)
            say("target %s" % num(mp["iq"]))
            hall_iq(mp["iq"], "1 tune", step / 2)
            measure("iq", None if sensor in HALLS else mp["iq"], "P1 iq step")
            wait(step / 2)
            say("target 0")
            measure("iq", 0.0, "P1 iq 0")
            wait(step / 2)
            sim("load=0")
            say("torque %d" % TORQUE["voltage"])
            say("ctrl %d" % CTRL["velocity"])
            wait(0.1)
    elif sensor != "observer":
        # continuation from a later phase: the motor values and current gains of phase 1 are still set (not judged),
        # otherwise estimated_current has no R and the PWM stays frozen (and foc_current runs on default gains)
        say("rl %s %s %s" % (num(R), num(L), num(KV)))
        say("tune %s" % num(mp["bw_current"]))
        wait(0.1)
    if want("2 torque") and sensor not in ("openloop", "observer"):
        begin("2 torque")
        sim("load=%s" % num(mp["hold"]))
        say("ctrl %d" % CTRL["torque"])
        say("torque %d" % TORQUE[torque])
        wait(0.05)
        x = mp["volts"] if torque == "voltage" else mp["iq"]
        # estimated_current: the library writes current x R; the board's MOSFETs (model rds, 5 mOhm) are in series,
        # so the true current is lower by R / (R + rds) (-8 % on the drone motor): the check expects that
        est = R / (R + model.get("rds", 0.005)) if torque == "estimated_current" else 1.0
        for k, val in enumerate((x, -x, 0.0)):
            say("target %s" % num(val))
            if torque != "voltage":
                hall_iq(val * est, "2 torque", step / 2)
            measure("iq", None if torque == "voltage" or (sensor in HALLS and val) else val * est,
                    "P2 %s %s" % (torque, num(val)))
            wait(step / 2)
        sim("load=0")
        wait(0.1)
    else:
        say("torque %d" % TORQUE[torque])
        if sensor == "openloop" and torque != "voltage":
            say("lim u %s" % num(mp["voltage_limit"]))  # open loop at the current limit from now on
    if want("3 velocity"):
        begin("3 velocity")
        if sensor == "openloop":
            say("ctrl %d" % CTRL["velocity_openloop"])
            seq = (vslow, -vslow, 0.0)
        else:
            say("ctrl %d" % CTRL["velocity"])
            say("pid vp %s" % num(gt["VEL_P"]))
            say("pid vi %s" % num(gt["VEL_I"]))
            seq = (v1, 1.5 * v1, v1) if sensor == "observer" else (v1, v2, vslow, 0.0)
        for val in seq:
            say("target %s" % num(val))
            dur = step * (1.5 if val == vslow else 1)
            if sensor == "openloop":
                # open loop: the rotor swings around the turning field (no damping), so the speed is judged on its
                # mean over the second half (angle travelled / time), not on settling
                measure("speed", None, "P3 v %s open loop" % num(val))
                extra.append(("mean_speed", "3 velocity", t[0] + dur / 2, t[0] + dur, {"target": val}))
            else:
                measure("speed", val, "P3 v %s" % num(val))
            wait(dur)
    if start_phase > PHASES.index("3 velocity") and sensor not in ("openloop", "observer"):
        # continuation: the velocity gains of phase 3 and the angle control of phase 4 are still set
        say("pid vp %s" % num(gt["VEL_P"]))
        say("pid vi %s" % num(gt["VEL_I"]))
        if want("5 ff") and not want("4 angle") and c["angle"] == "cascade_ff":
            say("ctrl %d" % CTRL["angle"])
            say("pid ap %s" % num(gt["ANGLE_P"]))
    if want("4 angle") and sensor != "observer":
        begin("4 angle")
        if sensor == "openloop":
            # angle_openloop moves at velocity_limit: a speed the rotor can follow (1000 = one jump, it stalls)
            say("lim v %s" % num(abs(vslow)))
            say("ctrl %d" % CTRL["angle_openloop"])
        elif c["angle"] == "nocascade":
            say("ctrl %d" % CTRL["angle_nocascade"])
            say("pid ap %s" % num(gt["NC_P"]))
            say("pid ad %s" % num(gt["NC_D"]))
        else:
            say("ctrl %d" % CTRL["angle"])
            say("pid ap %s" % num(gt["ANGLE_P"]))
        measure("angle", None, "P4 hold")
        wait(step / 2)
        a = mp["angle_move"] if sensor != "openloop" else min(mp["angle_move"], 3.0, 0.6 * abs(vslow) * step)
        for d in (a, -a):
            cmds.append((t[0], "%move " + num(d)))  # relative move: no Commander command (always code)
            measure("angle", None, "P4 move %s" % num(d), delta=d)
            wait(step)
        if sensor == "openloop":
            # down to a negative angle, from a start within 0..2 pi (velocity_openloop keeps its angle there): _sin of a
            # negative angle is 0 on an ARM processor (simplefoc/Arduino-FOC PR 524), not on a PC
            d = -(math.ceil(20 * math.pi) / 10 + 1)
            cmds.append((t[0], "%move " + num(d)))
            travel = round(abs(d / vslow), 3)
            measure("angle", None, "P4 below zero %s" % num(d), delta=d, settle_from=t[0] + travel)
            wait(travel + step)
            say("lim v 1000")
    if want("5 ff") and c["angle"] == "cascade_ff" and sensor not in ("observer", "openloop"):
        begin("5 ff")
        rate, dur = abs(vslow), 2.0
        tb = t[0]
        measure("angle", None, "P5 before")
        wait(step / 2)
        cmds.append((t[0], "%ffv " + num(rate)))
        cmds.append((t[0], "%ramp " + num(rate)))  # target moved at every loop (code: no Commander command)
        # judged on the mean speed over the last quarter of the ramp (angle travelled / time): with dry friction
        # (hub) or a coarse sensor the speed sticks and slips around the ramp rate, and a light rotor first stays
        # stuck by the static friction until the velocity integral breaks it (0.3 s on gimbal_light), then catches
        # up the angle lag, faster than the ramp, for a few tenths of a second more
        measure("speed", None, "P5 ff ramp speed")
        # judged on the last quarter; hall sensors: on the second half (on the hub the stick-slip period is ~0.35 s at
        # 1 rad/s, a quarter of the ramp holds about one cycle)
        q = 0.5 if sensor in HALLS else 0.75
        extra.append(("mean_speed", "5 ff", t[0] + q * dur, t[0] + dur, {"target": rate, "floor": floor}))
        wait(dur)
        cmds.append((t[0], "%ffv 0"))
        cmds.append((t[0], "%ramp 0"))
        measure("angle", None, "P5 ff end")
        wait(step / 2)
        # the move between the two holds (the angle phases' delta check needs the phase just before)
        # hall sensors: 3 sectors (the light gimbal rotor sticks and slips along the ramp and stops up to one sector
        # further: 2.6 sectors seen with hall_smooth, 20/12)
        mv = {"t_end0": t[0] - step / 4, "t_end1": t[0], "t_before1": tb + step / 2, "delta": rate * dur}
        if sensor in HALLS:
            mv["tol"] = 3 * 2 * math.pi / (6 * model["pp"])
        extra.append(("move", "5 ff", tb, t[0], mv))
    if want("6 limits"):
        begin("6 limits")
        cur = torque != "voltage"
        say("ctrl %d" % CTRL["velocity_openloop" if sensor == "openloop" else "velocity"])
        if sensor != "openloop":
            say("pid vp %s" % num(gt["VEL_P"]))
            say("pid vi %s" % num(gt["VEL_I"]))
        # voltage open loop: the open-loop voltage is the voltage limit (ALIGN_V), lowered to half
        ulim, uhi = (mp["align_v"] / 2, mp["align_v"]) if sensor == "openloop" else (mp["u_lim"], mp["voltage_limit"])
        say("lim %s %s" % (("c", num(mp["i_lim"])) if cur else ("u", num(ulim))))
        wait(0.05)
        tgt = vslow if sensor == "openloop" else (v1 if sensor == "observer" else vhi)
        say("target %s" % num(tgt))
        measure("speed", None, "P6 limited step")
        ilim = mp["i_lim"] if cur else ulim / R
        extra.append(("current_limit", "6 limits", t[0], t[0] + step, {"limit": ilim}))
        wait(step)
        say("lim %s %s" % (("c", num(mp["current_limit"])) if cur else ("u", num(uhi))))
        say("target %s" % num(0.0 if sensor not in ("observer",) else v1))
        wait(step / 2)
        if sensor not in ("openloop", "observer") and c["angle"] != "nocascade":
            say("ctrl %d" % CTRL["angle"])
            say("pid ap %s" % num(gt["ANGLE_P"]))
            say("lim v %s" % num(mp["w_lim"]))
            wait(0.05)
            cmds.append((t[0], "%move " + num(mp["w_lim"] * step * 2)))
            measure("speed", mp["w_lim"], "P6 velocity limit")
            wait(step)
            measure("speed", None, "P6 move end")
            wait(step * 1.25)  # the move takes 2 steps at w_lim: back to the high limit once it is done
            say("lim v 1000")
            wait(step)
            say("ctrl %d" % CTRL["velocity"])
            wait(0.05)
    if want("7 fault") and c["fault"] != "none":
        begin("7 fault")
        tgt = vslow if sensor == "openloop" else v1
        say("target %s" % num(tgt))
        # open loop: the rotor swings around the turning field, its speed is judged on the mean, as in phase 3
        swings = " open loop" if sensor == "openloop" else ""
        measure("speed", None if swings else tgt, "P7 before fault" + swings)
        if swings:
            extra.append(("mean_speed", "7 fault", t[0] + step / 2, t[0] + step, {"target": tgt}))
        wait(step)
        f = c["fault"]
        if f == "loop_pause":
            sim("loop_pause=0.02")
        elif f == "load_step":
            sim("load=%s" % num(mp["hold"] / 2))
        else:
            sim("hall_open=c")  # sensor_loss: hall only (no encoder / magnetic faults for now)
        fault_t = t[0]
        measure("speed", None, "P7 after %s%s" % (f, swings))
        cur_lim = mp["current_limit"] if torque != "voltage" else \
            (mp["align_v"] if sensor == "openloop" else mp["voltage_limit"]) / R
        extra.append(("fault", "7 fault", t[0], t[0] + step, {"limit": cur_lim}))
        wait(step)
        marks["_fault"] = fault_t
    if endurance and want("8 endurance") and c["fault"] == "none":
        # endurance (optional, --endurance s): a long run at the step speed, half forward, half backward; the speed
        # must hold and the current stay within its limit all along
        begin("8 endurance")
        say("ctrl %d" % CTRL["velocity_openloop" if sensor == "openloop" else "velocity"])
        if sensor != "openloop":
            say("pid vp %s" % num(gt["VEL_P"]))
            say("pid vi %s" % num(gt["VEL_I"]))
        wait(0.05)
        half = round(endurance / 2, 3)
        base = vslow if sensor == "openloop" else v1
        for k, tgt in enumerate((base, -base if sensor != "observer" else base)):
            say("target %s" % num(tgt))
            # judged on its mean only where the other phases are too (hall steps, open loop, bare stepper)
            on_mean = sensor in HALLS or sensor == "openloop" or mp.get("speed_mean")
            measure("speed", None if on_mean else tgt, "P8 endurance %s%s" % (num(tgt), " (mean)" if on_mean else ""))
            extra.append(("mean_speed", "8 endurance", t[0] + half / 4, t[0] + half, {"target": tgt, "floor": floor}))
            if torque != "voltage":
                extra.append(("current_limit", "8 endurance", t[0] + 1.0, t[0] + half,
                              {"limit": mp["current_limit"]}))
            wait(half)
        say("target 0")
        measure("speed", None, "P8 stop (mean)")  # ends the last speed window (not judged itself)
        wait(step / 2)
    # bare stepper (speed_mean): the detent torque shakes the light rotor, so every speed target is judged on the
    # mean speed over the second half of its window (angle travelled / time) instead of settling.
    # hall sensors: the 60 degree steps of the field angle give a torque ripple at each edge, the speed too
    if mp.get("speed_mean") or sensor in HALLS:
        ph_sorted = sorted(phases, key=lambda p: p["t"])
        for k, p in enumerate(ph_sorted):
            if p["quantity"] == "speed" and p["target"] is not None and \
                    not any(x in p["label"] for x in FREE_PHASES + ("P8 endurance",)):
                t1 = ph_sorted[k + 1]["t"] if k + 1 < len(ph_sorted) else t[0]
                t0 = p.get("settle_from", p["t"])
                extra.append(("mean_speed", phase_name(p["label"]), (t0 + t1) / 2, t1,
                              {"target": p["target"], "floor": floor}))
                p["target"] = None
                p["label"] += " (mean)"
    # ---- scenario dict
    d = defaults()
    s = rs.merge(d, {"monitors": mp["monitors"], "limits": spec["limits"],
                     "settle": {"band_abs": {"speed": mp["band"]}}})
    # band relative to the target for speed and current only (an angle is an absolute position: 5 % of 28 rad is
    # not a settling band)
    br = s["settle"]["band_rel"]
    s["settle"]["band_rel"] = {"speed": br, "iq": br, "id": br, "angle": 0.0}
    # angle moves: the motor's tolerance; hall sensors: at least 2.5 hall sectors (6 per electrical turn)
    tol = mp.get("angle_tol", spec["limits"]["delta_error"])
    if sensor in HALLS:  # the smoothing interpolates while turning, not at rest: same resolution at a hold
        # 2.5 hall sectors (a move is read from two held positions, each up to one sector off, plus the stop)
        tol = max(tol, 2.5 * 2 * math.pi / (6 * model["pp"]))
    s["limits"] = dict(s["limits"], delta_error=tol)
    s["settle"]["band_abs"] = dict(s["settle"]["band_abs"], angle=max(s["settle"]["band_abs"]["angle"], tol))
    # current sense errors (offset drift, gain, coarse ADC): the true current is off by up to ~30 mA
    # (10-bit ADC: at least one step, 98 mA on the drone's 50 mV/A sense: the current loop holds an offset of that size at 0)
    if c["variant"] in ("sense_errors", "adc_10bit"):
        extra_i = 0.03
        if c["variant"] == "adc_10bit":
            extra_i = max(extra_i, ADC_RANGE / 1024 / (mp["cs_mv_per_a"] / 1000.0))
        s["settle"]["band_abs"] = dict(s["settle"]["band_abs"], iq=s["settle"]["band_abs"]["iq"] + extra_i)
    if "board" in c:  # what an STM32 cannot do better: one step of the PWM (or as much of zero error), one of analogRead() (10 bits)
        steps = max(model["vbus"] / BOARD_PWM_STEPS / model["R"], 3.3 / 4096 / (ESC1_MV_PER_A / 1000) if c["board"] == ESC1 else 0,
                    ADC_RANGE / 1024 / (mp["cs_mv_per_a"] / 1000.0) if cs and not low_side(c) else 0)
        s["settle"]["band_abs"] = dict(s["settle"]["band_abs"], iq=s["settle"]["band_abs"]["iq"] + steps)
        if sensor in ("magnetic_analog", "magnetic_pwm"):  # one step of the sensor: 1006 a turn, or 1 us of the 1023 us of the pulse
            s["limits"]["zero_error"] = max(s["limits"]["zero_error"], 2 * math.pi / 1000 * model["pp"])
    tag = tag_of(c)
    sid = "%s/%s%s%s" % (c.get("group", "phased"), tag, "" if drive == "code" else "@commander",
                              "" if not start_phase else "~from%d" % start_phase)
    s.update(id=sid, combo=c, drive=drive, start_phase=start_phase, example=build_key(c), motor=mname,
             series="phased", variant=c["variant"], summary=tag, src=("tests/phased.yaml", 1), about="")
    cfg = dict(model)
    cfg["modulation"] = MODULATION[c["modulation"]]
    if stepper:
        cfg.setdefault("th0", 0)  # the stepper model's own default (the sensor truth defaults to 20 deg otherwise)
    cfg.update(wiring)
    cfg.update({"loop_us": s["loop_us"], "calc_us": round(s["loop_us"] * s["calc_part"], 1), "pwm": mp.get("pwm", s["pwm"]),
                # at 16 kHz, 1 ms is a whole number of PWM periods: the trace would always show the same instant of the ripple of the current
                "rec_dt": s["rec_dt"] * (1.01 if c.get("board") in GD32 else 1),
                "mon_i_max": s["monitors"]["i_max"], "mon_i_t": s["monitors"]["i_t"],
                "mon_w_max": s["monitors"]["w_max"], "mon_i_max_setup": s["monitors"]["i_max_setup"]})
    if low_side(c):  # without margin the readings are wrong at the highest duty cycles: not an error by itself
        cfg.update(spec["low_side"], **({} if LOW_SIDE != "no-margin" else {"mon_ls_err": 0}))
    if sensor == "observer" and spec.get("observer_cs_noise_lsb"):
        # a real current sense is never exactly 0 at rest: one LSB of noise (12 bits) so that the observer's
        # flux does not stay at exactly (0, 0), where _atan2(0, 0) is NaN (#583: kept in the main suite's
        # perfect-sense scenarios); the variants below may set their own noise
        cfg["cs_noise"] = spec["observer_cs_noise_lsb"] * ADC_RANGE / 4096 / (mp["cs_mv_per_a"] / 1000.0)
    cfg.update(var.get("model", {}))
    for k, f in var.get("scale", {}).items():
        if k in cfg or k == "L":
            cfg[k] = cfg.get(k, 2e-3) * f
    # three amplifiers, one of them inverted: an error of the zero common to the three phases no longer cancels. The steps
    # of the current then depend on that error (dev: one step of the ADC, a current of +0.05 A at 0, settled in 0.6 ms;
    # 1.2 ms with the right zero, as with a normal sensor): dev is no reference for them, the limits still count
    s["iq_alone"] = "board" in c and "pin_cs_c" in cfg and any(cfg.get("cs_inv_" + p) for p in "abc")
    if special.get("wrap"):  # the 32-bit clock of the board goes back to 0 during the run (32-bit program, also on a computer: with
        # 64 bits the clock goes on while the library keeps some instants on 32 bits, and the open loop turns 10 times too fast)
        cfg["micros_start"] = 2 ** 32 - special["wrap"] * 1e6
    for k, val in var.get("settings", {}).items():
        s[k] = val
        cfg[k] = val
    if start_phase > 0 and sensor in ALIGNED:
        tr = rs.alignment_truth(cfg)
        cfg.update(start_phase=start_phase, true_dir=1 if tr["direction"] == "CW" else -1, true_zero=tr["zero"])
    for kind, _, _, _, p in extra:
        if kind == "charac":  # the values of this board, the variant motor_values included
            p.update(R=cfg["R"], L=cfg.get("L", L))
    s["tsim"] = t[0] + 0.5
    cfg["tsim"] = s["tsim"]
    s["cfg"] = cfg
    s["commands"] = sorted(cmds, key=lambda x: x[0])
    s["expects"] = []
    s["aligns"] = [(None, "setup")] if start_phase == 0 and sensor in ALIGNED else []
    s["phases"] = sorted(phases, key=lambda p: p["t"])
    s["ino"] = [SKETCH]
    s["ino_root"] = "suite"
    s["derive"] = None
    s["serial_ok"] = ["Phased sketch ready"]
    s["arch"] = build.arch_of(BUILD, c.get("board", "32" if special.get("wrap") else "64"))
    s["defines"] = defines
    s["drivers"] = ["encoders/MXLEMMING_observer"] if sensor == "observer" else \
        ["encoders/smoothing"] if sensor == "hall_smooth" else []
    s["marks"] = marks
    s["step_s"] = step
    s["extra"] = extra
    s["known_bugs"] = [k for k in spec.get("known_bugs", []) if {"arm": build.on_arm(BUILD), "stm32": "board" in c}.get(k.get("processor"), True)]
    s["phase_list"] = [p for p in PHASES if p in marks or p == "prologue"]
    return s


def combos(spec, motors, variants, faults=False, trapezoid=False, strength=None, special=False):
    """Combinations: the full product of the `full_product` axes (ideal variant), plus a t-way covering set
    (`strength`: 2 = all pairs, 3 = all triples) of every axis. The default set has no trapezoid modulation, no
    fault phase and no wiring-fault variant (trapezoids are rarely used, fault injection tests special cases more
    than the library); --trapezoid and --faults ADD their own covering sets (of the trapezoid values / of the faults
    with the other axes),
    so the default combinations, and their reference, stay the same whatever the options.
    `special`: only what these two add, and the sets of the characterisation and of the endurance (`special` in the yaml),
    each with its "group"."""
    faults, trapezoid = faults or special, trapezoid or special
    cfgv = spec["config_variants"]
    ok = lambda c: valid(c, motors, variants, cfgv)  # noqa: E731
    full = spec["axes"]
    fault_vars = [v for v in full["variant"] if (cfgv.get(v) or {}).get("fault")]
    base = dict(full, modulation=[m for m in full["modulation"] if not m.startswith("trap")], fault=["none"],
                variant=[v for v in full["variant"] if v not in fault_vars])
    seed, t = spec.get("seed", 1), strength or spec.get("strength", 2)
    def cover(axes):
        found = []
        if spec.get("full_product"):
            # every valid combination of the axes that change the library code path, on the first (ideal) value of
            # the other axes (board / motor variants)
            names = list(axes)
            fixed = {n: axes[n][:1] for n in names if n not in spec["full_product"]}
            for vals in itertools.product(*(fixed.get(n, axes[n]) for n in names)):
                c = dict(zip(names, vals))
                if ok(c):
                    found.append(c)
        return found + pairwise(axes, ok, seed, t, done=found)

    out = cover(base)
    for added in spec.get("added_values") or []:  # sets of their own: the combinations above stay the same
        axes = dict(base, **{k: v for k, v in added.items() if k != "cover"})
        out += pairwise(axes, ok, seed, 2, done=out) if added.get("cover") == "pairs" else cover(axes)
    default = len(out)
    if trapezoid:
        out += pairwise(dict(base, modulation=[m for m in full["modulation"] if m.startswith("trap")]), ok, seed, t)
    if faults:
        out += pairwise(dict(base, fault=full["fault"]), ok, seed, t)
        out += pairwise(dict(base, variant=fault_vars), ok, seed, t)
    if special:
        played = out[:default]
        out = [dict(c, group="trapezoid" if c["modulation"].startswith("trap") else "faults") for c in out[default:] if c not in played]
        for group in ("charac", "endurance"):
            axes = dict(base, **spec["special"][group].get("axes", {}))
            out += [dict(c, group=group) for c in pairwise(axes, ok, seed, 2)]
    seen, uniq = set(), []
    for c in out:
        k = tuple(sorted(c.items()))
        if k not in seen:
            seen.add(k)
            uniq.append(c)
    return uniq


# ------------------------------------------------------------------------------------------------ checks
def phase_name(label):
    """The phase of a measured phase label (P<n> ...)."""
    m = re.search(r"\bP(\d)\b", label)
    return next(p for p in PHASES if p.startswith(m.group(1) + " ")) if m else "prologue"


def phase_of(s, label_or_time):
    """The phase a check belongs to: from its label (P<n> ...) or from a time after setup()."""
    if isinstance(label_or_time, str):
        m = re.search(r"\bP(\d)\b", label_or_time)
        if m:
            return next(p for p in PHASES if p.startswith(m.group(1) + " "))
        if "prologue" in label_or_time or "align" in label_or_time or label_or_time.startswith("setup"):
            return "prologue"
        if label_or_time.startswith("p0 start"):
            return "prologue"
        return None
    best = "prologue"
    for p, t0 in sorted(s["marks"].items(), key=lambda kv: kv[1]):
        if not p.startswith("_") and label_or_time >= t0:
            best = p
    return best


def extra_checks(s, a):
    """The pass criteria of this suite beyond the measures: auto-tuned gains, current under the lowered limit, no
    runaway after the fault, hall state decoded by the library."""
    out = []
    lim = s["limits"]
    serial = a.get("serial", "")
    tr = a.get("trace")
    for kind, ph, t0, t1, p in s["extra"]:
        if kind == "gains":
            # code drive: "gains q P: a I: b ..."; commander drive: replies "PID curr q| P: a" ...
            # the last print: with --phase0 the sketch first prints the gains from the measured R and L
            m = re.findall(r"gains q P: (\S+) I: (\S+) d P: (\S+) I: (\S+)", serial)
            vals = [float(x) for x in m[-1]] if m else None
            if not vals:
                got = [re.findall(r"PID curr %s\| %s: (-?[0-9.]+)" % (ax, g), serial) for ax, g in
                       (("q", "P"), ("q", "I"), ("d", "P"), ("d", "I"))]
                vals = [float(x[-1]) for x in got] if all(got) else None
            if not vals:
                out.append({"name": "%s gains" % ph, "ok": False, "phase": ph, "detail": "gains not printed"})
                continue
            for name, v, want in (("q P", vals[0], p["P"]), ("q I", vals[1], p["I"]), ("d P", vals[2], p["P"]),
                                  ("d I", vals[3], p["I"])):
                ok = abs(v - want) <= lim["gain_rel"] * abs(want) + 1e-6
                out.append({"name": "%s gain %s" % (ph, name), "kind": "limit", "value": v, "limit": want,
                            "ok": ok, "phase": ph, "detail": "%.6g, expected %.6g (R, L x 2 pi bw)" % (v, want)})
        elif kind == "charac":
            m = re.search(r"measured R: (\S+) L: (\S+)", serial)
            if not m:
                out.append({"name": "%s R, L" % ph, "ok": False, "phase": ph, "detail": "not printed"})
                continue
            for name, v, want in (("R", float(m.group(1)), p["R"]), ("L", float(m.group(2)), p["L"])):
                ok = abs(v - want) <= lim["charac_rel"] * want
                out.append({"name": "%s measured %s" % (ph, name), "kind": "limit", "value": v, "limit": want,
                            "ok": ok, "phase": ph, "detail": "%.4g, model %.4g" % (v, want)})
            # gains auto-tuned from the measured values (first gains print) vs the ones of the true motor
            g = re.search(r"gains q P: (\S+) I: (\S+) d P: (\S+) I: (\S+)", serial)
            if g:
                w = 2 * math.pi * p["bw"]
                for name, v, want in (("q P", float(g.group(1)), p["L"] * w), ("q I", float(g.group(2)), p["R"] * w),
                                      ("d P", float(g.group(3)), p["L"] * w), ("d I", float(g.group(4)), p["R"] * w)):
                    ok = abs(v - want) <= lim["gain_rel_measured"] * abs(want)
                    out.append({"name": "%s gain %s" % (ph, name), "kind": "limit", "value": v, "limit": want,
                                "ok": ok, "phase": ph, "detail": "%.6g, true motor %.6g" % (v, want)})
        elif kind in ("current_limit", "fault") and tr:
            t = tr["t"]
            peak, over = 0.0, 0.0
            bound = p["limit"] * (lim["limit_factor"] if kind == "current_limit" else lim["fault_factor"])
            if kind == "current_limit" and s["combo"]["torque"] == "estimated_current":
                bound = p["limit"] * lim["limit_factor_estimated"]  # the limit bounds an estimate, not a measure
            dt = t[1] - t[0] if len(t) > 1 else 1e-3
            run = 0.0
            for k, tk in enumerate(t):
                if not (t0 <= tk < t1):
                    continue
                i = max(abs(tr["ia"][k]), abs(tr["ib"][k]), abs(tr["ic"][k]))
                peak = max(peak, i)
                run = run + dt if i > bound else 0.0
                over = max(over, run)
            if kind == "current_limit":
                # the limit bounds the current vector the library asks for: its amplitude sqrt(id^2 + iq^2), averaged
                # over 10 ms (current loop transients and the hall / PWM ripple are not what the limit is about)
                amp = [math.hypot(tr["id"][k], tr["iq"][k]) for k, tk in enumerate(t) if t0 <= tk < t1]
                n = max(1, int(round(0.01 / dt)))
                what = "current amplitude, 10 ms mean"
                if s["combo"]["sensor"] == "hall":
                    # hall: each edge turns the field by 60 degrees at once; at speed the back-emf then drives
                    # current spikes of several A through L before the current loop catches up (physics of an
                    # uninterpolated hall angle). The limit is judged on the torque current, 50 ms mean
                    amp = [tr["iq"][k] for k, tk in enumerate(t) if t0 <= tk < t1]
                    n = max(1, int(round(0.05 / dt)))
                    what = "torque current iq (hall), 50 ms mean"
                avg = max((abs(sum(amp[j:j + n])) / n for j in range(0, max(1, len(amp) - n + 1))), default=0.0)
                ok = avg <= bound
                out.append({"name": "%s true current" % ph, "kind": "limit", "value": avg, "limit": bound,
                            "ok": ok, "phase": ph, "detail": "%s, max %.3g A (phase peak "
                            "%.3g A), allowed %.3g A" % (what, avg, peak, bound)})
            else:
                ok = over <= lim["fault_time"]
                out.append({"name": "%s current after fault" % ph, "kind": "limit", "value": over,
                            "limit": lim["fault_time"], "ok": ok, "phase": ph,
                            "detail": "above %.3g A for %.3f s (peak %.3g A)" % (bound, over, peak)})
        if kind == "mean_speed" and tr:
            t = tr["t"]
            ks = [k for k, tk in enumerate(t) if t0 <= tk <= t1]
            mean = (tr["angle"][ks[-1]] - tr["angle"][ks[0]]) / (t[ks[-1]] - t[ks[0]]) if len(ks) > 1 else math.nan
            err = mean - p["target"]
            tol = max(lim["mean_speed_rel"] * abs(p["target"]), 0.05, p.get("floor", 0.0))
            out.append({"name": "%s mean speed %s" % (ph, num(p["target"])), "kind": "limit", "value": err,
                        "limit": tol, "ok": abs(err) <= tol, "phase": ph,
                        "detail": "mean %.4g rad/s (angle travelled / time), target %s" % (mean, num(p["target"]))})
        if kind == "iq_range" and tr:
            v = measures.mean(measures.window(tr["t"], tr["iq"], t0, t1))
            lo, hi = sorted((0.5 * p["target"], 1.05 * p["target"]))
            out.append({"name": "%s iq at rest %s" % (ph, num(p["target"])), "kind": "limit", "value": v,
                        "limit": p["target"], "ok": lo - 0.02 <= v <= hi + 0.02, "phase": ph,
                        "detail": "mean %.4g A, allowed %.3g..%.3g (hall: field up to one sector off)" % (v, lo, hi)})
        if kind == "move" and tr:
            ts = tr["t"]
            a0 = measures.mean(measures.window(ts, tr["angle"], p["t_before1"] - step_q(s), p["t_before1"]))
            a1 = measures.mean(measures.window(ts, tr["angle"], p["t_end0"], p["t_end1"]))
            err = a1 - a0 - p["delta"]
            mtol = max(lim["delta_error"], p.get("tol", 0.0))
            out.append({"name": "%s move" % ph, "kind": "limit", "value": err, "limit": mtol,
                        "ok": abs(err) <= mtol, "phase": ph,
                        "detail": "move %.4g rad, commanded %.4g rad" % (a1 - a0, p["delta"])})
    fault_t = s["marks"].get("_fault", 1e9)
    for e in a.get("events", []):
        if e["kind"] in ("hall_state_invalid", "hall_state_wrong"):
            first = float(e["first"]) - a["info"].get("t_setup", 0)
            if first >= fault_t:
                continue  # after the hall fault: expected
            if s["combo"]["variant"] == "hall_swapped" and e["kind"] == "hall_state_wrong":
                continue  # wires swapped: the library reads the pins, not the model
            out.append({"name": "hall state (%s)" % e["kind"], "ok": False, "phase": phase_of(s, first),
                        "detail": "%s: first at %.3f s, %s times" % (e["detail"], first, e["count"])})
    return out


def step_q(s):
    return s["step_s"] / 4


def tag_phases(s, checks):
    for c in checks:
        if c.get("phase"):
            continue
        ph = phase_of(s, c["name"])
        if c["name"] == "serial" and "Ld>Lq" in c.get("detail", "") and "0 charac" in s["phase_list"]:
            ph = "0 charac"  # a warning of characteriseMotor(), not of the start-up
        if "setup_timeout" in c["name"]:
            ph = "prologue"  # its time (setup_max) counts from power-up, not from the end of setup()
        if ph is None:
            m = re.search(r"first at (-?[0-9.]+) s", c.get("detail", ""))
            ph = phase_of(s, float(m.group(1))) if m else "prologue"
        c["phase"] = ph
    return checks


def blocking(s):
    """Phases the next ones depend on: the start-up, the current loop, the torque and the velocity; in open loop, the
    position too. (The characterisation is not one: the next phases use the true motor values.)"""
    return ("prologue", "1 tune", "2 torque", "3 velocity") + \
        (("4 angle",) if s["combo"]["sensor"] == "openloop" else ())


def stopping_phase(s, per, status, was):
    """The first failed phase after which the run no longer counts, None if there is none. A phase that fails on dev too
    (`was`: the phases of the reference run) or, without a reference, a known bug does not stop: it would hide what
    the tested version breaks in the next phases."""
    for p in s["phase_list"]:
        if per[p] == "fail" and p in blocking(s) and (was.get(p) != "fail" if was else status == "fail"):
            return p
    return None


def known_checks(s, failed, was, dev):
    """The known bugs with a `check:` (one phase, some checks of it) that this run meets on this processor. The reference is
    made on a PC, where they do not show: returns (bug or None, was, dev) with the phase failed in the reference too, unless
    another check fails there. `not:` runs it is not about; `check:` one name or several; `sometimes:` it does not show in all of
    these runs, so one that passes was not repaired."""
    for k in s.get("known_bugs", []):
        if "check" not in k or k["phase"] not in s["phase_list"] or not known_as(s["id"], k["match"]):
            continue
        if "not" in k and known_as(s["id"], k["not"]):
            continue
        names = [k["check"]] if isinstance(k["check"], str) else k["check"]
        here = [c for c in failed if c["phase"] == k["phase"]]
        if not here and k.get("sometimes"):
            continue
        if not all(any(fnmatch.fnmatch(c["name"], n) for n in names) for c in here):
            return None, was, dev
        return k, was and dict(was, **{k["phase"]: "fail"}), dev and dict(dev, **{k["phase"]: "fail"})
    return None, was, dev


def new_failures(per, was):
    """The phases that fail here and not in the reference run (`was`: its phases)."""
    return [p for p, x in per.items() if x == "fail" and was.get(p) != "fail"] if was else []


INIT_STEPS = ["init", "index", "dir", "zero", "current", "spin-up"]  # "init": a failure that cannot be placed
INIT_GROUPS = {"sensor": ["init", "index", "dir", "zero", "spin-up"], "current": ["current"]}  # columns of the report


def init_steps(s):
    """The steps of the start-up phase this run has, in the order of initFOC(): index search, direction (with the pole
    pair check), zero angle, current sense alignment; sensorless: the open-loop spin-up."""
    sensor = s["combo"]["sensor"]
    align = sensor in ALIGNED and not s["start_phase"]  # continuations: stored alignment
    has = {"index": sensor == "encoder", "dir": align, "zero": align, "current": has_cs(s["combo"]),
           "spin-up": sensor == "observer"}
    return [n for n in INIT_STEPS if has.get(n)]


def step_at(text):
    """The start-up step that is running after this debug output of the library, None if it says nothing. The library
    is silent between the index search and the direction: a stop there counts as index."""
    for step, starts in (("current", ("Align current sense",)), ("zero", ("sensor dir:", "PP check", "Skip dir calib")),
                         ("index", ("Index search",)), ("dir", ("Align sensor",))):
        if any(x in text for x in starts):
            return step
    return None


def measured(checks):
    """What characteriseMotor() found, stored in the reference."""
    return {c["name"]: c["value"] for c in checks if c["phase"] == "0 charac" and " measured " in c["name"] and "value" in c}


def worse_than_dev(checks, ref):
    """The values of characteriseMotor() that are outside the limits and further from the true ones than on dev, by more than a tenth
    and 5 % of the value. dev itself is outside: the result of the phase alone would hide a change that makes it worse."""
    out = []
    for name, dev in ((ref or {}).get("_measured") or {}).items():
        for c in checks:
            if c["name"] == name and not c["ok"] and abs(c["value"] - c["limit"]) > 1.1 * abs(dev - c["limit"]) + 0.05 * c["limit"]:
                out.append({"name": name + " (dev)", "kind": "limit", "value": c["value"], "limit": dev, "ok": False, "phase": c["phase"],
                            "detail": "%.4g, on dev %.4g, model %.4g" % (c["value"], dev, c["limit"])})
    return out


def init_step(c, setup, returned, steps):
    """The start-up step a failed check belongs to ("init" if unknown)."""
    name, detail = c["name"], c.get("detail", "")
    printed = re.search(r"printed '(.*)'", detail)
    step = None
    if name == "serial" and printed:
        line = printed.group(1)
        step = "dir" if "PP check" in line or "notice movement" in line else \
            step_at(setup[:setup.index(line)]) if line in setup else None
    elif not returned and ("setup_timeout" in name or name == "run" or "not here" in detail):
        step = step_at(setup)
    elif "direction" in name or name.startswith("hall state"):
        step = "dir"
    elif "zero" in name:
        step = "zero"
    elif "spin-up" in steps:
        step = "spin-up"
    return step if step in steps else "init"


def split_init(s, per, checks, serial, stopped=True):
    """Results of the start-up steps, {step: pass | fail | None (after a failure)}; sets the "step" of the failed
    start-up checks. A failure is always in the result, under "init" if the step is unknown."""
    steps = init_steps(s)
    if per.get("prologue") != "fail":
        return {n: per.get("prologue") for n in steps}
    setup, returned, _ = serial.partition("[sim] setup() returned")
    bad = set()
    for c in checks:
        if not c["ok"] and c.get("phase") == "prologue":
            c["step"] = init_step(c, setup, returned, steps)
            bad.add(c["step"])
    bad = bad or {"init"}
    out, failed = {}, False
    for n in (["init"] if "init" in bad else []) + steps:
        out[n] = "fail" if n in bad else None if failed and (stopped or not returned) else "pass"
        failed = failed or n in bad
    return out


def verdict(s, a, ref, was=None, keep_going=False, unstable=(), unsure=()):
    """`unstable`: the phases that pass or fail on dev when it is a little varied: a result there is never a difference
    with dev. `unsure`: the phases that passed when the run was played again a little varied (suite/spread.py):
    their measures do not count."""
    v = rs.judge(s, a, ref, by_phase=True)
    if v.get("no_build"):  # nothing ran: no phase passed, none is worth playing again
        return dict(v, checks=tag_phases(s, v["checks"]), phases={p: "no build" for p in s["phase_list"]},
                    first_fail=None, known_bug=None, dev=(ref or {}).get("_phases"))
    # phases measured only to cut the time line (the limited step is checked on its true current, the end of the
    # velocity-limited move only lets it finish): their speed is not judged
    v["checks"] = [c for c in v["checks"] if not any(x in c["name"] for x in FREE_PHASES)]
    a["serial"] = open(os.path.join(a["dir"], "serial.log"), errors="replace").read() if a.get("dir") else ""
    stop = a.get("stopped")
    if stop is None:
        checks = tag_phases(s, v["checks"] + extra_checks(s, a))
    else:  # stopped before the end: judge what was finished, blame the phase it stopped in
        at = PHASES.index(phase_of(s, stop))
        done = dict(s, extra=[x for x in s["extra"] if (PHASES.index(x[1]) < at if x[3] is None else x[3] <= stop)])
        checks = tag_phases(s, [dict(c, phase=phase_of(s, stop)) if c["name"] == "run" else c
                                for c in v["checks"]] + extra_checks(done, a))
    for c in checks:
        if s.get("iq_alone") and not c["ok"] and c.get("kind") == "reference" and "value" in c and " iq " in c["name"]:
            c.update(ok=True, detail="not compared: depends on the zero error of the reference")
    worse = worse_than_dev(checks, ref)
    checks += worse
    for c in checks:
        if not c["ok"] and c["phase"] in unsure and spread.may_vary(c):
            c.update(ok=True, unsure=True)
        elif ((ref or {}).get("_phases") or {}).get(c["phase"]) == "fail":  # the limits still count
            rs.not_compared(c)
    failed = [c for c in checks if not c["ok"]]
    per = {}
    for p in s["phase_list"]:
        per[p] = "fail" if any(c["phase"] == p for c in failed) else \
            "pass" if a.get("trace") and (stop is None or s["marks"].get(p, 0) <= stop) else None
    dev = (ref or {}).get("_phases")
    was, dev = [d and {p: per[p] if p in unstable and per.get(p) in ("pass", "fail") else x for p, x in d.items()}
                for d in (was, dev)]
    first = next((p for p in s["phase_list"] if per[p] == "fail"), None)
    status = "fail" if failed else "pass"
    kb = next((k for k in s.get("known_bugs", []) if "check" not in k and known_as(s["id"], k["match"])), None)
    here, was, dev = known_checks(s, failed, was, dev)
    if here and per.get(here["phase"]) == "fail":
        if kb:
            kb = dict(kb, about="%s; %s" % (kb["about"], here["about"]))
        elif was or all(c["phase"] == here["phase"] for c in failed):
            kb = here
    if failed and kb:
        status = "known bug"  # reported upstream: shown, does not fail the suite
    elif failed and s["combo"].get("modulation", "").startswith("trap"):
        # trapezoid modulations: a poor commutation, what fails on dev too is shown only; a phase that
        # passed in the reference (dev) and fails now is a regression
        regress = [p for p in s["phase_list"] if per[p] == "fail" and (dev or {}).get(p) == "pass"]
        status = "fail" if regress else "informative"
    if failed and not kb and ref is not None and (ref.get("_status") in ("fail", "dev fails too")
                                                  or any(per.get(p) == "fail" for p in unstable)):
        status = "dev fails too"
    if status in ("known bug", "dev fails too") and not s["start_phase"] and new_failures(per, was):
        status = "fail"  # fails in a phase that dev passes: not (only) what dev already has
    elif worse:
        status = "fail"
    elif status == "pass" and not s["start_phase"] and "fail" in (dev or {}).values():
        status = "fixed"  # nothing fails any more
    stopped_by = None if keep_going else stopping_phase(s, per, status, was)
    if stopped_by:
        # one simulation plays the whole time line: what follows the error ran, but is not judged
        at = PHASES.index(stopped_by)
        per = {p: x if PHASES.index(p) <= at else "skipped" for p, x in per.items()}
        checks = [c for c in checks if PHASES.index(c["phase"]) <= at]
    init = split_init(s, per, checks, a["serial"], bool(stopped_by))
    return {"status": status, "checks": checks, "phases": per, "first_fail": first, "stopped_by": stopped_by, "init": init,
            "known_bug": kb["about"] if kb else None, "dev": dev,
            "repaired": [p for p, x in per.items() if x == "pass" and (dev or {}).get(p) == "fail"],
            "unsure": [p for p in s["phase_list"] if any(c.get("unsure") and c["phase"] == p for c in checks)]}


# ------------------------------------------------------------------------------------------------ main
def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--lib", default="dev")
    ap.add_argument("--drivers", default=rs.DEFAULT_DRIVERS)
    ap.add_argument("--filter", default="*", help="glob(s) of scenario ids, comma separated")
    g = ap.add_mutually_exclusive_group()
    g.add_argument("--reference", default=DEFAULT_REFERENCE)
    g.add_argument("--no-reference", action="store_true")
    ap.add_argument("--save-reference")
    ap.add_argument("--out", default=os.path.join(ROOT, "out", "phased"))
    ap.add_argument("--cache", default=os.path.join(ROOT, ".cache"))
    ap.add_argument("--jobs", type=int, default=os.cpu_count() or 2)
    ap.add_argument("--timeout", type=int, default=600)
    ap.add_argument("--build", choices=list(build.BUILDS), default="computer", help=build.BUILD_HELP)
    ap.add_argument("--board", choices=BOARDS + MORE + M0 + GD32 + ESP32 + [ESC1],
                    help="the library with its own STM32 code on this simulated processor (docs/stm32.md)")
    ap.add_argument("--tim2", action="store_true", help="--board: the PWM on TIM2, a timer without repetition counter")
    ap.add_argument("--six-pwm", nargs="?", const="hardware", choices=["hardware", "software"],
                    help="--board: a 6PWM driver, its dead time made by the timer (hardware, default) or by the duty cycles "
                         "of six independent outputs (software). esc1 always has the first one")
    ap.add_argument("--stm32", metavar="BOARDS", help="the runs of tests/phased.yaml (stm32) on simulated STM32, with their own reference: "
                    "names of --board, comma separated, all, shared (each run on one of the boards), or espressif (a few runs on each ESP32)")
    ap.add_argument("--phase0", action="store_true", help="also phase 0 (characterisation, slow)")
    ap.add_argument("--endurance", type=float, default=0.0,
                    help="also phase 8: a long run of this many seconds (half forward, half backward)")
    ap.add_argument("--inertia", type=float, default=1.0, metavar="FACTOR",
                    help="factor on the inertia of every motor, e.g. 1.001: how much a result depends on nothing in particular")
    ap.add_argument("--start-us", type=float, default=0, metavar="US",
                    help="the board starts so many microseconds later, e.g. 7: the same question")
    ap.add_argument("--faults", action="store_true",
                    help="also the fault injection: phase 7 and the wiring-fault variants (optional, off by default)")
    ap.add_argument("--trapezoid", action="store_true",
                    help="also the trapezoid modulations Trapezoid_120 / _150 (optional, off by default)")
    ap.add_argument("--special", action="store_true",
                    help="only the runs that the default set does not have: injected faults, trapezoid modulations, characterisation, "
                         "endurance (special in tests/phased.yaml), with their own reference")
    ap.add_argument("--low-side", nargs="?", const="margin", choices=["margin", "no-margin"],
                    help="only the runs of a three phase motor with a current sense, read by a low-side sense with the "
                         "conversion times of an STM32F103 (phased.yaml). margin (default): driver.voltage_limit leaves "
                         "it enough time, compared with tests/reference/low_side.json; no-margin: it does not, "
                         "judged on the fixed limits only unless --reference names a reference")
    ap.add_argument("--strength", type=int,
                    help="covering strength: 2 = all pairs of values, 3 = all triples (default: phased.yaml)")
    ap.add_argument("--no-continue", action="store_true", help="do not play failed runs again from the next phase")
    ap.add_argument("--keep-going", action="store_true",
                    help="judge every phase, also after a new failure in a phase the next ones depend on")
    ap.add_argument("--list", action="store_true")
    ap.add_argument("--alone", action="store_true",
                    help="play each scenario from power-up, even when others start the same way (suite/share.py)")
    ap.add_argument("--programs", metavar="FILE", help="only build, and write what identifies each program (suite/unchanged.py)")
    ap.add_argument("--same", metavar="FILE", help="the programs that are the same as with the reference: their runs are not "
                    "played (suite/unchanged.py); also with --plan and --merge")
    ap.add_argument("--reuse-runs", action="store_true",
                    help="keep the result of a run already in --out with the same scenario and an older binary "
                         "(analysis or report changes without playing everything again)")
    g = ap.add_argument_group("several machines (suite/split.py)")
    g.add_argument("--plan", type=int, metavar="N", help="share the runs between N machines at most, and stop")
    g.add_argument("--plan-out", default="plan.json", help="file for --plan")
    g.add_argument("--only", help="only these motor-sensor pairs, comma separated (from --plan)")
    g.add_argument("--part", help="write the results to this file for --merge, no report")
    g.add_argument("--merge", metavar="DIR", help="no run: one report from the --part files of this directory")
    args = ap.parse_args()
    if args.six_pwm and (not args.board or args.tim2 or args.board == ESC1 and args.six_pwm == "software"):
        ap.error("--six-pwm needs --board, without --tim2; esc1: hardware only")
    if args.save_reference and (args.part or args.merge):
        ap.error("--save-reference needs the whole suite on one machine")
    if args.stm32:
        if args.board or args.tim2 or args.low_side or args.six_pwm:
            ap.error("--stm32 already chooses the board and the current sense")
        if args.save_reference and os.path.abspath(args.save_reference) == os.path.abspath(DEFAULT_REFERENCE):
            ap.error("--stm32: the stored reference is the one of the generic board, save another file")
        if args.reference == DEFAULT_REFERENCE:
            args.reference = STM32_REFERENCE
    if args.special:
        if args.board or args.stm32 or args.low_side or args.faults or args.trapezoid or args.phase0 or args.endurance:
            ap.error("--special already chooses the runs")
        if args.save_reference and os.path.abspath(args.save_reference) == os.path.abspath(DEFAULT_REFERENCE):
            ap.error("--special: the stored reference is the one of the default runs, save another file")
        if args.reference == DEFAULT_REFERENCE:
            args.reference = SPECIAL_REFERENCE
    if args.low_side:
        if args.save_reference and os.path.abspath(args.save_reference) == os.path.abspath(DEFAULT_REFERENCE):
            ap.error("--low-side: the stored reference is the one of the inline sense, save another file")
        if args.reference == DEFAULT_REFERENCE:
            args.no_reference |= args.low_side != "margin"
            args.reference = LOW_SIDE_REFERENCE
    args.plots = "none"

    spec = load("phased.yaml")
    motors = load("motors.yaml")["motors"]
    variants = load("variants.yaml")["variants"]
    cfgs = spec["config_variants"]
    cs = combos(spec, motors, variants, args.faults, args.trapezoid, args.strength, args.special)
    global ENDURANCE, BUILD, LOW_SIDE, BOARD_TIM2
    if args.board:
        BOARD_TIM2 = args.tim2
        if args.six_pwm or args.board == ESC1:
            cs = [as_six(c, args.six_pwm or "hardware", args.board) for c in cs if on_six(c, motors, args.board)]
            cs = [c for k, c in enumerate(cs) if c not in cs[:k]]
        else:
            cs = [dict(c, board=args.board) for c in cs if on_board(c, motors)]
    if args.stm32:
        cs = on_stm32(spec, cs, args.stm32, motors, variants)
    LOW_SIDE = args.low_side
    ENDURANCE = args.endurance
    BUILD = args.build
    scen = [make(c, cfgs, motors, variants, spec, phase0=args.phase0) for c in cs]
    # commander drive: the first combination of each sensor, played through the Commander
    seen = set()
    for c in cs if not (args.stm32 or args.special) else []:
        if c["sensor"] not in seen:
            seen.add(c["sensor"])
            scen.append(make(c, cfgs, motors, variants, spec, drive="commander", phase0=args.phase0))
    if args.low_side:
        scen = [s for s in scen if low_side(s["combo"])]
    scen = [s for s in scen if any(fnmatch.fnmatch(s["id"], f) for f in args.filter.split(","))]
    if args.only:
        scen = [s for s in scen if split.unit(s) in args.only.split(",")]
    if not scen and not args.plan:
        print("no run matches %r (--list shows them)" % args.filter)
        return 2
    whole = scen
    if args.no_reference or args.save_reference:
        args.same = None  # no result to take
    scen, kept = unchanged.split(scen, unchanged.read(args.same, "stm32" if args.stm32 else "low_side" if args.low_side else "phased"))
    if args.plan:
        if not whole:
            raise SystemExit("no run matches --filter %s" % args.filter)
        lib = rs.library.resolve(args.lib, os.path.join(args.cache, "lib"))  # the same commit on every machine
        with open(args.plan_out, "w") as f:
            json.dump({"library": args.lib if lib["repo"] == "local" else "%s@%s" % (lib["repo"], lib["sha"]),
                       "machines": [",".join(m) for m in split.plan(scen, split.fewer(args.plan, scen, whole))]}, f)
        return 0
    scen = [spread.varied(s, (args.inertia, args.start_us)) for s in scen]
    if args.list:
        for s in scen:
            print(s["id"])
        print("%d runs (%d combinations)" % (len(scen), len(cs)))
        return 0
    os.makedirs(args.out, exist_ok=True)
    verdicts.clear(args.out)
    if args.merge:
        lib, ref_label, allscen, results = split.load_parts(args.merge, scen, args.lib)
        if kept:
            with open(args.reference) as f:
                stored = json.load(f)
            ref_label, scen = stored["library"]["label"], whole
            allscen = with_kept(whole, kept, allscen, results, stored["scenarios"])
        write_report(args.out, lib, allscen, results, spec, cs, ref_label)
        return summary(args, lib, scen, allscen, results)
    ref, ref_label = None, None
    if not args.no_reference and os.path.exists(args.reference):
        with open(args.reference) as f:
            stored = json.load(f)
        ref, ref_label = stored["scenarios"], stored["library"]["label"]

    # traces kept in memory only for the Commander comparison (about 3 MB of trace per run)
    keep = {s["id"] for s in scen if s["drive"] == "commander"}
    keep |= {k.replace("@commander", "") for k in keep}

    def judged(s, a, keep_going=False, unsure=()):
        r = (ref.get(s["id"]) or {}) if ref is not None else None
        # a continuation that is not in the reference: the phases of the run it continues
        base = r or (ref or {}).get(s["id"].split("~from")[0]) or {}
        return verdict(s, a, r, base.get("_phases"), keep_going or args.keep_going or bool(args.save_reference),
                       base.get("_unstable", ()), unsure), base.get("_phases")

    def play(batch, sub, keep_going=False):
        def post(s, a):
            v, _ = judged(s, a, keep_going)
            if s["id"] not in keep:
                a.pop("trace", None)
            return a, v
        return rs.run_library(args.lib, batch, args, os.path.join(args.out, sub), post)

    def confirm(batch, sub):
        """Plays the runs that fail again a little varied: the phases that pass often enough are not a regression
        (suite/spread.py)."""
        left, passed = {}, {}
        for s in batch:
            a, v = results[s["id"]]
            if ref is None or v["status"] != "fail" or v.get("no_build") or not a.get("dir"):
                continue
            full = dict(rs.analyse(s, a["dir"]), dir=a["dir"])  # every phase, also after the one that stops the run
            v, was = judged(s, full, keep_going=True)
            todo = spread.to_confirm(v, was, blocking(s))
            if todo:
                left[s["id"]], passed[s["id"]] = (s, todo), dict.fromkeys(todo, 0)
        for k in range(len(spread.CONFIRM)):
            again = [spread.confirming(s, k) for i, (s, need) in left.items() if spread.undecided(need, passed[i], k)]
            if not again:
                break
            _, more = play(again, "%s-varied%d" % (sub, k), keep_going=True)
            for i, (_, v) in more.items():
                for p in left[i][1]:
                    passed[i][p] += v["phases"].get(p) == "pass"
        for i, (_, need) in left.items():
            ok = {p for p, n in need.items() if passed[i][p] >= n}
            if ok:
                s, a = left[i][0], results[i][0]
                results[i] = a, judged(s, dict(rs.analyse(s, a["dir"]), dir=a["dir"]), unsure=ok)[0]

    lib, results = play(scen, "lib")
    confirm(scen, "lib")
    # runs that failed in a phase that does not stop them: again from the next phase (up to 3 times)
    allscen = list(scen)

    def again(batch):
        return [s for s in batch if results[s["id"]][1]["first_fail"] and not results[s["id"]][1].get("stopped_by")
                and s["drive"] == "code"]
    pending = again(scen)
    for rnd in range(3):
        if args.no_continue or not pending:
            break
        nxt = []
        for s in pending:
            ff = results[s["id"]][1]["first_fail"]
            later = [p for p in PHASES[PHASES.index(ff) + 1:] if p != "0 charac"]
            if not later or s["combo"].get("group") == "charac":  # nothing after it depends on the measured values
                continue
            c = make(s["combo"], cfgs, motors, variants, spec, start_phase=PHASES.index(later[0]))
            if len(c["phase_list"]) <= 1:
                continue
            if c["id"] in results:  # fails in the start-up again: the same run
                continue
            c["parent"], c["round"] = s["id"], rnd + 1
            nxt.append(c)
        if not nxt:
            break
        _, more = play(nxt, "cont%d" % rnd)
        results.update(more)
        confirm(nxt, "cont%d" % rnd)
        allscen += nxt
        pending = again(nxt)

    # commander drive vs code drive: the same trace
    for s in allscen:
        if s["drive"] != "commander" or results[s["id"]][1].get("no_build"):
            continue
        twin = s["id"].replace("@commander", "")
        a1, a0 = results[s["id"]][0], results.get(twin, (None,))[0]
        same, diff = False, "no code run"
        if a0 and a0.get("trace") and a1.get("trace"):
            t0, t1 = a0["trace"], a1["trace"]
            n = min(len(t0["t"]), len(t1["t"]))
            diff = max(max(abs(t0[k][i] - t1[k][i]) for i in range(n)) for k in ("w", "iq", "angle"))
            same = diff == 0 and len(t0["t"]) == len(t1["t"])
            diff = "max difference %.3g (w, iq, angle)" % diff
        v = results[s["id"]][1]
        v["checks"].append({"name": "same trace as the code drive", "ok": same, "phase": "prologue", "detail": diff})
        if not same:
            v["status"] = "fail"
    if kept and not args.part:
        scen, allscen = whole, with_kept(whole, kept, allscen, results, ref)
    if args.part:  # judged in the report of --merge
        split.save_part(args.part, lib, ref_label, allscen, results)
        summary(args, lib, scen, allscen, results)
        return 0
    write_report(args.out, lib, allscen, results, spec, cs, ref_label)
    if args.save_reference and lib.get("build_errors"):
        print("reference not written: the library does not compile")
    elif args.save_reference:
        def stored(res):
            return {sid: dict({k: ph["values"] for k, ph in a["measures"].items()},
                              _status="no build" if v.get("no_build") else v["status"],
                              _phases=v["phases"], **({"_measured": measured(v["checks"])} if "0 charac" in v["phases"] else {}))
                    for sid, (a, v) in res.items()}
        # the same runs a little varied: what this version covers by itself
        refd = spread.add_spread(stored(results), [
            stored(play([spread.reference(s, k) for s in allscen], "varied%d" % k)[1])
            for k in range(len(spread.REFERENCE))])
        spread.save(args.save_reference, {
            "library": {k: v for k, v in lib.items() if k != "path"}, "compiler": build.compiler_version(),
            "created": datetime.datetime.now(datetime.timezone.utc).strftime("%Y-%m-%d %H:%M UTC"), "scenarios": refd})
        print("reference written: %s" % args.save_reference)
    return summary(args, lib, scen, allscen, results)


def with_kept(whole, kept, played, results, ref):
    """Adds the result of the runs that were not played (suite/unchanged.py). Returns all the runs, in the order of a complete
    suite: the continuations at the end."""
    results.update({s["id"]: unchanged.phased(s, ref.get(s["id"]) or {}) for s in kept})
    return whole + [s for s in played if s.get("round")]


def summary(args, lib, scen, allscen, results):
    """Prints the totals; the exit code: 1 if a run failed."""
    nfail = sum(v["status"] == "fail" for sid, (a, v) in results.items() if "~from" not in sid)
    print("%d runs (+%d continuations), %d failed%s -> %s" % (
        len(scen), len(allscen) - len(scen), nfail, report.build_count(lib, [v for _, v in results.values()]),
        args.part or os.path.join(args.out, "report.md")))
    return 1 if nfail or lib.get("build_errors") else 0


def shown(line):
    """A report line with the phase names as shown: init for the prologue, no phase numbers."""
    line = re.sub(r"~from(\d)", lambda m: " from " + PHASES[int(m.group(1))].split()[-1], line)
    line = re.sub(r"\bp\d+ P\d ", "", line)
    # only where a phase name stands (column, [phase], start of a check name): "move 3 angle" is a target of 3 rad
    return re.sub(r"(\[|\*\*|\| |\] )\d (%s)\b" % "|".join(p.split()[1] for p in PHASES[1:]), r"\1\2",
                  line.replace("prologue", "init"))


SUMMARY_MAX = 1000000  # bytes: GitHub refuses the summary of a step above 1 MiB

# the columns of the report: what they test, and their steps in the order they are played (text shown over the title of a
# column; docs/phased.md has more)
COLUMN_HELP = {
    "build": ("The sketch compiles with this version of the library", {}),
    "sensor": ("Start-up of the sensor", {
        "init": "Start-up failure that could not be placed on a step", "index": "Index search of the encoder",
        "dir": "Sensor direction and number of pole pairs", "zero": "Zero electrical angle",
        "spin-up": "Sensorless: open loop, then the loop closes"}),
    "current": ("Alignment of the current sense with the driver phases", {}),
    "charac": ("characteriseMotor()", {
        "R and L": "Measured resistance and inductance", "gains": "Current loop gains computed from them"}),
    "tune": ("tuneCurrentController()", {
        "gains": "P and I computed from R and L", "step": "The current reaches the target, rotor held",
        "stop": "The current goes back to 0"}),
    "torque": ("Torque mode, rotor held: the true current reaches each target", {
        "+": "Positive target", "-": "Negative target", "0": "Back to 0"}),
    "velocity": ("Velocity mode: the speed reaches each target", {
        "step": "From 0 to the target", "reverse": "To a negative target", "slow": "Low speed target", "stop": "Back to 0", "faster": "Sensorless: 1.5 x the speed",
        "back": "Sensorless: back to the first speed"}),
    "angle": ("Position mode: the rotor moves by the distance asked", {
        "hold": "Stays still", "move": "Forward move", "back": "Backward move",
        "negative": "Open loop: move to a negative angle"}),
    "ff": ("Moving position target with velocity feed-forward", {
        "hold": "Stays still before the ramp", "ramp": "Mean speed = speed of the target",
        "end": "Settles after the ramp", "dist": "Total move = move of the target"}),
    "limits": ("Limits lowered while the motor runs", {
        "current": "Current (or voltage) limit during a speed step", "speed": "Speed limit during a move"}),
    "fault": ("Fault injected while turning", {
        "before": "Speed before the fault", "after": "No runaway current after it"}),
    "endurance": ("Long run", {
        "+": "Mean speed held", "-": "Mean speed held", "current": "Current within its limit all along"}),
}


def step_name(s, name, phase):
    """The step of a phase a check belongs to, in plain words (see COLUMN_HELP). Checks that belong to no step
    (monitors, exit code, warnings) keep their own name."""
    rest = name[len(phase) + 1:] if name.startswith(phase + " ") else name
    m = re.match(r"p(\d+) ", name)  # p<n>: the n-th measured window
    label = next((p["label"] for p in s["phases"][int(m.group(1)):][:1]), "") if m else ""
    words = (label or rest).replace(" (mean)", "")
    value = re.search(r"(-?[0-9.]+)( open loop)?$", words)
    value = float(value.group(1)) if value else None
    sign = "0" if value == 0 else "-" if value is not None and value < 0 else "+"
    if not m and not name.startswith(phase + " "):
        return {"run": "stopped", "serial": "warning"}.get(name, name.replace("monitor ", "").replace("_", " "))
    if phase in ("0 charac", "1 tune"):
        return "gains" if "gain" in rest else "R and L" if "measured" in rest else \
            "stop" if words.endswith("iq 0") else "step"
    if phase == "2 torque":
        return sign
    if phase == "3 velocity":
        seq = [p["label"].replace(" (mean)", "").replace(" open loop", "") for p in s["phases"] if "P3 v " in p["label"]]
        seq = [float(x.split()[-1]) for x in seq]
        names = {"openloop": ["step", "reverse", "stop"],
                 "observer": ["step", "faster", "back"]}.get(s["combo"]["sensor"], ["step", "reverse", "slow", "stop"])
        k = int(m.group(1)) - next((n for n, p in enumerate(s["phases"]) if "P3 v " in p["label"]), 0) if m else \
            next((n for n, v in enumerate(seq) if v == value), -1)
        return names[k] if 0 <= k < len(names) else "speed"
    if phase == "4 angle":
        return "hold" if "hold" in words else "negative" if "below zero" in words else "back" if value is not None and value < 0 else "move"
    if phase == "5 ff":
        return "hold" if "before" in words else "end" if "end" in words else "ramp" if "speed" in words else "dist"
    if phase == "6 limits":
        return "speed" if "speed" in words or "velocity" in words else "current"
    if phase == "7 fault":
        return "before" if "before" in words or "speed" in words else "after"
    if phase == "8 endurance":
        return "current" if "current" in words else sign
    return rest


def phase_steps(s, checks, phase):
    """{step: pass | fail} of a phase, in the order they are played."""
    out = {}
    for c in checks:
        if c.get("phase") == phase:
            n = step_name(s, c["name"], phase)
            out[n] = "fail" if not c["ok"] or out.get(n) == "fail" else "pass"
    order = list(COLUMN_HELP[phase.split()[-1]][1])
    return dict(sorted(out.items(), key=lambda x: order.index(x[0]) if x[0] in order else 99))


def table(columns, rows):
    """An HTML table with a title over the steps of each column (Markdown has no such title). columns: names; rows:
    [([first cells], [(symbol, {step: symbol}) or None if not part of the run, one per column])]. A column shows the
    steps that were played in these rows; a run without steps there (skipped, ...) has one symbol across. End tags that
    HTML makes optional are left out: GitHub limits the size of a report."""
    url = report.sources() + "docs/phased.md"
    top, sub, steps = "", "", []
    for k, column in enumerate(columns):
        text, help_ = COLUMN_HELP[column]
        seen = {n for _, cells in rows if cells[k] for n in cells[k][1]}
        steps.append([n for n in help_ if n in seen] + sorted(seen - set(help_)))
        n = len(steps[k])
        # the documentation is one click away, the help is shown under the mouse
        name = '<a href="%s#%s" title="%s">%s</a>' % (url, column, text, column)
        top += "<th %s>%s" % ('colspan="%d"' % n if n > 1 else 'rowspan="2"', name)
        if n > 1:
            sub += "".join('<th title="%s">%s' % (help_.get(x, ""), x) for x in steps[k])
    out = ["<table>", '<tr><th rowspan="2">run<th rowspan="2">status' + top, "<tr>" + sub]
    for first, cells in rows:
        line = "<tr>" + "".join("<td>" + x for x in first)
        for cell, names in zip(cells, steps):
            wide = '<td colspan="%d" align="center">' % len(names) if len(names) > 1 else "<td>"
            if cell and len(names) > 1 and cell[1]:
                line += "".join("<td>" + cell[1].get(n, "") for n in names)
            else:
                line += wide + (cell[0] if cell else "")
        out.append(line)
    return out + ["</table>", ""]


def worst(results):
    """One result for several steps: fail if one failed, None (skipped) if one was not played."""
    results = list(results)
    return "fail" if "fail" in results else "pass" if results and all(x == "pass" for x in results) else None


def tally(status):
    """The result of a group of runs: "all 72 passed", "60 failed / 72", "1 known bug / 72"..."""
    n = len(status)
    other = ["%d %s" % (status.count(x), "failed" if x == "fail" else x) for x in
             ["fail"] + sorted(set(status) - {"fail", "pass"}) if x in status]
    return "%s / %d" % (", ".join(other), n) if other else "all %d passed" % n if n > 1 else "passed"


def write_report(out, lib, scen, results, spec, cs, ref_label=None, with_steps=True):
    cell = report.cell

    def group(init, was, steps):
        """(symbol, {step: symbol}) of start-up steps: the worst result, and each of them. No steps when one symbol
        says it all: skipped, or fixed (the reference does not tell which step failed)."""
        steps = [n for n in steps if n in init]
        if not steps:
            return None
        one = cell(worst(init[n] for n in steps), worst(was[n] for n in steps))
        return one, {} if one in ("➖", "❌→✅") or not with_steps else {n: cell(init[n], was[n]) for n in steps}

    def played(s, v, p, before):
        """The same for a phase. The reference has one result per phase: a step is known to have passed there only if
        the whole phase did."""
        if p not in v["phases"]:
            return None
        one, steps = cell(v["phases"][p], before), phase_steps(s, v["checks"], p)
        if one in ("➖", "❌→✅") or worst(steps.values()) != v["phases"][p] or not with_steps:
            return one, {}  # as above, or the steps do not explain the result
        was = "pass" if before == "pass" else None
        return one, {n: cell(x, was) for n, x in steps.items()}
    inits = {s["id"]: results[s["id"]][1].get("init") or split_init(s, {}, [], "") for s in scen}
    boards = sorted({s["combo"]["board"] for s in scen if "board" in s["combo"]})
    lines = ["# Phased suite" + (" on a simulated %s%s" % (", ".join(b.upper() if b in ESP32 else "STM32" + b.upper() for b in boards), ", PWM on TIM2" if BOARD_TIM2 else "") if boards else ""), "",
             "Library %s @ %s. %d combinations, %d runs with the continuations and the Commander drive." % (
                 lib.get("repo", "?"), rs.library.short(lib.get("sha", "?")), len(cs), len(scen)), "",
             "The column titles explain the phases and their steps (mouse over, or click). A new failure in a phase the next ones depend on stops the run there (see the failed checks); a failure already "
             "known on dev does not. `from angle`: played again from that phase, with the true alignment.", ""]
    n = sum(bool(results[s["id"]][1].get("same")) for s in scen)
    if n:
        lines += [unchanged.line(n, len(scen)) + " Status: *as dev*.", ""]
    broken = {s["id"]: results[s["id"]][0]["build_error"] for s in scen if results[s["id"]][0].get("build_error")}
    top = lines + report.build_section(lib, broken, len(scen))
    lines = []
    groups = {}  # one foldable table per sensor, with the columns its runs use
    for s in scen:
        groups.setdefault(s["combo"]["sensor"], []).append(s)
    for sensor, runs in groups.items():
        icols = [g for g, steps in INIT_GROUPS.items() if any(n in inits[s["id"]] for s in runs for n in steps)]
        cols = [p for p in PHASES[1:] if any(p in s["phase_list"] for s in runs)]
        status = [results[s["id"]][1]["status"] for s in runs]
        lines += ["<details%s><summary><b>%s</b>: %s</summary>" % (
            " open" if "fail" in status else "", sensor, tally(status)), ""]
        rows = []
        for s in runs:
            a, v = results[s["id"]]
            dev = {} if s["start_phase"] else v.get("dev") or {}  # continuations: only complete runs are compared with dev
            init = inits[s["id"]]
            # the reference has one result for the whole start-up: a failure on dev counts for the step that fails here, or
            # for the last one
            dev_init, bad = dev.get("prologue"), [n for n, x in init.items() if x == "fail"] or list(init)[-1:]
            was = {n: "pass" if dev_init == "pass" or dev_init and n not in bad else dev_init for n in init}
            rows.append(([s["id"].replace("phased/", ""),
                          "<b>does not compile</b>" if v.get("no_build") else v["status"] + (" (as dev)" if v.get("same") else "")],
                         [(cell("fail" if v.get("no_build") else "pass", "pass" if dev else None), {})] +
                         [group(init, was, INIT_GROUPS[g]) for g in icols] +
                         [played(s, v, p, dev.get(p)) for p in cols]))
        lines += table(["build"] + icols + [p.split()[-1] for p in cols], rows) + ["</details>", ""]
    lines += report.legend(ref_label)
    lines += ["## Failed checks", ""]
    for s in scen:
        a, v = results[s["id"]]
        bad = [c for c in v["checks"] if not c["ok"]]
        if not bad or v.get("no_build"):  # build errors: once, at the top
            continue
        lines.append("### %s (%s)" % (s["id"], v["status"]))
        if v.get("stopped_by"):
            at = v["stopped_by"]
            if at == "prologue":
                at = next((n for n, x in v["init"].items() if x == "fail"), at)
            lines += ["Stopped by a new failure in phase **%s**: the next phases are not judged." % at, ""]
        if v.get("known_bug"):
            lines.append("Known bug%s: %s" % (" on dev" if v["status"] == "fail" else "", v["known_bug"]))
        for c in bad[:12]:
            lines.append("- [%s] %s: %s" % (c.get("step") or c.get("phase"), c["name"], rs_describe(c)))
        if len(bad) > 12:
            lines.append("- ... %d more" % (len(bad) - 12))
        lines.append("")
    unsure = [(s["id"], c) for s in scen for c in results[s["id"]][1]["checks"] if c.get("unsure")]
    if unsure:
        lines += ["## Different from dev, but not every time", "",
                  "Not counted as failures: these runs depend on details (the phase passes when the run is played again with the inertia "
                  "changed by 0.05 to 0.15 % and a start 2 to 25 us later, 150 to 800 with a PWM sensor, and calculations 2 us shorter to 3 us longer).", ""]
        lines += ["- %s [%s] %s: %s" % (i, c.get("step") or c["phase"], c["name"], rs_describe(c)) for i, c in unsure] + [""]
    # the phases keep their full names ("prologue", "3 velocity") in the code, the reference and summary.json
    text = "\n".join(top + [shown(x) for x in lines]) + "\n"
    if len(text.encode()) > SUMMARY_MAX and with_steps:  # too long: one column per phase
        return write_report(out, lib, scen, results, spec, cs, ref_label, with_steps=False)
    with open(os.path.join(out, "report.md"), "w") as f:
        f.write(text)
    summ = {s["id"]: {"status": results[s["id"]][1]["status"], "phases": results[s["id"]][1]["phases"],
                      "first_fail": results[s["id"]][1]["first_fail"],
                      "stopped_by": results[s["id"]][1].get("stopped_by"),
                      "init": results[s["id"]][1].get("init"), "why": why(results[s["id"]][1]),
                      "only_measures": report.only_measures(results[s["id"]][1]),
                      "repaired": results[s["id"]][1].get("repaired", []),  # phases that fail on dev and pass now
                      "same": bool(results[s["id"]][1].get("same")), "marks": s["marks"]} for s in scen}
    with open(os.path.join(out, "summary.json"), "w") as f:
        json.dump(summ, f, indent=1, sort_keys=True)
    # a continuation is the same run, played further
    verdicts.write(out, "end-to-end", lib, BUILD, {i: (v["status"], v["why"]) for i, v in summ.items() if "~from" not in i})


def why(v):
    """What was measured by the first failed check of the phase that failed first ("" if nothing failed)."""
    at = v.get("stopped_by") or v.get("first_fail")
    bad = [c for c in v["checks"] if not c["ok"]]
    return report.short_reason({"checks": [c for c in bad if c.get("phase") == at] or bad})


def rs_describe(c):
    return report.describe(c)


if __name__ == "__main__":
    verdicts.run(main)
