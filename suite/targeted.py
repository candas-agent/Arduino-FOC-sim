#!/usr/bin/env python3
"""Targeted tests: many short independent cases, each on one calibration or calculation of the library.

    python3 suite/targeted.py                                # simplefoc/Arduino-FOC@dev, every case
    python3 suite/targeted.py --lib pull/123                 # compared with dev, played in the same run
    python3 suite/targeted.py --filter 'current_sense_*'     # some cases; --list to see them
See docs/targeted.md. Cases: tests/targeted.yaml. Report: out/targeted/report.md.
Exit code: 0 no unexpected failure, 1 at least one, 2 nothing could be run (build, filter).
"""
import argparse
import csv
import fnmatch
import html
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
import avr  # noqa: E402
import build  # noqa: E402
import library  # noqa: E402
import report as rep  # noqa: E402
import run_suite  # noqa: E402
import stm32core  # noqa: E402
import utility_examples  # noqa: E402
import verdicts  # noqa: E402

ROOT = build.ROOT
SENSORS = {"magnetic": 0, "encoder": 1, "encoder_index": 2, "hall": 3, "I2C_AS5600": 4, "I2C_AS5048B": 4,
           "analog": 5, "PWM": 6, "PWM_pulseIn": 7, "generic": 8, "linear_hall": 9}
GROUPS = {"clarke": 0, "park": 1, "modulation": 2, "pid": 3, "filter": 4,
          "angles": 10, "basic": 11, "extreme_modulation": 12, "bad_input": 13, "accuracy": 14, "integers": 20,
          "hall": 30, "encoder": 31, "encoder_index": 32, "magnetic": 33,
          "outputs": 40, "phase_states": 41, "trapezoidal": 42, "timer_choice": 50, "timer_outputs": 51,
          "i2c": 60, "i2c_faults": 61, "i2c_bus": 62, "analog": 63, "pwm": 64, "pwm_faults": 65, "pwm_clock": 66, "spi": 67,
          "monitor": 70, "monitor_effect": 71, "target_limits": 72, "command_lines": 73, "motor_commands": 74, "bad_limits": 75, "measure": 76, "other_commands": 77, "command_list": 78, "no_sensor": 79, "no_sensor_time": 84,
          "limit": 100, "pulled_to_0": 101, "no_margin": 102, "enable": 103, "top_speed": 104, "top_speed_no_margin": 105,
          "feed_forward": 80, "open_loop": 81, "stop_restart": 82, "torque_limit": 83, "mxlemming": 90, "mxlemming_motion": 91, "smoothing_halls": 110, "smoothing_slow_sensor": 111,
          "smoothing_top_speed": 120, "observer_top_speed": 121, "step_dir": 130, "generic_sensor": 131, "generic_current_sense": 132,
          "linear_hall": 140}
MODULATIONS = {"SinePWM": 0, "SpaceVectorPWM": 1, "Trapezoid_120": 2, "Trapezoid_150": 3}
SIX_PWM_PINS = {"pin_ah": 5, "pin_al": 7, "pin_bh": 6, "pin_bl": 11, "pin_ch": 9, "pin_cl": 12}
# axes whose values are names for several simulator values (sim/magnetic.h)
CHOICES = {
    "chip": {"AS5600": {"i2c_chip": 1}, "AS5048B": {"i2c_chip": 2}, "MT6701": {"i2c_chip": 3}},
    "bus": {"free": {}, "blocked": {"i2c_sda_low": 9}, "for_good": {"i2c_sda_low": 1e6, "bus_result": 2},
            "clock_held": {"i2c_scl_low": 1, "bus_result": 1}},
    "output": {"usual": {}, "part": {"an_lo": 102, "an_hi": 921}, "noise": {"an_noise": 1.5}},
}
# two linear halls (sim/magnetic.h): in front of the magnets of the rotor, 10 bit ADC, or of one magnet on the shaft, 12 bit ADC
CHOICES["magnet"] = {"rotor": {"lin_pp": "pp"}, "shaft": {
    "lin_pp": 1, "an_bits": 12, "lin_mid_a": 2120, "lin_mid_b": 1980, "lin_amp_a": 1440, "lin_amp_b": 1760, "an_noise": 2}}
# a skateboard outrunner (5065 size, about 290 rpm/V) on 6 battery cells: very low resistance
CHOICES["load"] = {"wheel": {"cur_p": 0.75, "cur_i": 290, "run_s": 0.8}, "outrunner": dict(
    pp=7, R=0.030, L=14e-6, kv=294, J=2e-4, tc=0.016, B=0, vbus=25.2, cs_gain=0.02, cs_noise=0.06, cur_p=0.044, cur_i=94,
    torque_a=20, run_s=0.4, mon_i_max=150)}
# loop_us: time of loop(), 100 us measured on a B-G431B-ESC1 (STM32G431, 170 MHz)
CHOICES["top_speed_of"] = {
    "wheel": {"cur_p": 0.4, "cur_i": 155, "torque_a": 2, "loop_us": 100, "run_s": 6, "vel_p": 0.3, "vel_i": 3, "vel_tf": 0.01, "mon_i_max": 20},
    "outrunner": dict(CHOICES["load"]["outrunner"], loop_us=100, run_s=2, vel_p=0.1, vel_i=1),
    "drone": dict(pp=7, R=0.060, L=15e-6, kv=1700, J=1e-5, tc=2e-4, B=1e-7, vbus=8, cs_gain=0.05, cs_noise=0.024, pwm=40000,
                  cur_p=0.06, cur_i=240, torque_a=5, loop_us=50, run_s=1, vel_p=0.03, vel_i=0.3, mon_i_max=100)}
# sketches/targeted_stm32_adc: number of each wiring there
MCU_WIRINGS = ["TIM1", "TIM2", "TIM3", "two_sensors", "channel_0", "two_motors", "read_first", "six_pwm_no_timer",
               "ADC3", "ADC4_TIM20", "ADC5_TIM20"]
# sketches/targeted_stm32_inline: number of each use of analogRead() there
ANALOG_USES = ["inline", "inline_two_motors", "low_side_and_pin", "low_side_and_sensor", "low_side_and_inline", "inline_and_regular", "low_side_refused"]
# sketches/targeted_stm32_sensors: number of each sensor there
MCU_SENSORS = ["encoder", "encoder_index", "encoder_and_low_side", "hall", "pwm_pulse_in", "pwm_interrupts", "hw_encoder", "hw_encoder_80000",
               "hw_encoder_set_angle"]
# sketches/targeted_gd32_motor: number of each use there
GD32_USES = ["6pwm", "low_side", "low_side_and_analog_read", "analog_read", "inline", "3pwm", "emergency_stop"]
# sketches/targeted_stm32_bus: number of each chip and situation there
BUS_SENSORS = ["AS5047", "MA730", "AS5047_and_encoder", "AS5600", "AS5600_400_kHz_before_init", "AS5600_400_kHz", "AS5600_unplugged", "AS5600_bus_stuck"]
# sketches/targeted_stm32_serial: number of each use there
SERIAL_USES = ["sending", "receiving", "100_commands_per_s", "no_pause_no_answer", "no_pause", "no_pause_LF", "monitor"]
# sketches/targeted_stm32_protect: number of each use there
PROTECTIONS = ["pin", "pin_before_init", "comparator_A", "comparator_B", "comparator_C", "loop", "loop_stops"]
# sketches/targeted_chip_numbers and targeted_avr_motor: number of each use there; timer0: PWM on the pins of the timer of micros()
CHIP_NUMBERS = ["functions", "currents", "voltages", "encoder_2048", "encoder_8192", "encoder_10000", "magnetic_14_bits", "magnetic_15_bits", "magnetic_16_bits"]
CHIP_USES = ["clock", "clock_timer0", "clock_restarts", "clock_restarts_timer0", "voltage", "voltage_timer0", "angle", "current", "current_timer0",
             "open_loop", "halls", "halls_timer0"]
# sketches/targeted_stm32_pwm_input: number of each signal there
PWM_SIGNALS = ["1_kHz", "200_Hz", "short_pulse", "speed_and_direction"]
# sketches/targeted_stm32_two_motors: the timers of its two motors
MCU_MOTORS = ["TIM1_TIM8", "TIM8_TIM1", "TIM1_TIM8_6PWM", "TIM1_PC6", "TIM1_TIM4", "TIM4_TIM1", "TIM2_TIM4", "TIM1_TIM3+4"]
# sketches/targeted_esp32_pwm: number of each group of motors there; targeted_esp32_adc: of each current sense
ESP32_PWM = ["1PWM", "2PWM", "3PWM", "4PWM", "6PWM", "two_3PWM", "two_3PWM_two_frequencies", "four_3PWM", "three_4PWM", "6PWM_and_two_3PWM", "two_6PWM"]
ESP32_CURRENT = ["inline", "two_inline", "low_side_10_kHz", "low_side_25_kHz", "low_side_50_kHz", "low_side_6PWM", "two_low_side", "low_side_and_inline",
                 "low_side_and_pin", "low_side_and_pin_adc2", "low_side_and_sensor", "low_side_and_encoder", "low_side_10_kHz_and_pin", "inline_adc2", "low_side_10_kHz_and_encoder"]
# sketches/targeted_driver_sensors: number of each sensor of Arduino-FOC-drivers there
CHIPS = ["A1334", "AEAT8800Q24", "AS5047", "AS5047_fast", "AS5047U", "AS5048A", "AS5048A_precise", "AS5145", "AS5600", "KTH7812", "MA330", "MA730", "MA730_SSI",
         "MA735", "MA735_SSI", "MT6701_SSI", "MT6816", "MT6826S", "MT6835", "SC60228", "hysteresis", "hall_any"]
GATE_DRIVERS = ["DRV8316", "DRV832x", "DRV8376", "TMC6200", "SimpleFOCNano"]  # sketches/targeted_gate_drivers
DRIVER_COMMS = ["packets_text", "packets_binary", "i2c", "telemetry", "settings"]  # sketches/targeted_driver_comms
SMALL_CLASSES = ["PreciseAngle", "TrapezoidalPlanner", "GenericVoltageSense"]  # sketches/targeted_driver_utilities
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
    mega = v.pop("mega", 0)
    if mega:
        cfg["mega"] = 1
    sensor = v.pop("sensor", 0)
    if str(sensor).startswith("I2C"):
        cfg["i2c_chip"] = 2 if sensor == "I2C_AS5048B" else 1
    sensor = SENSORS.get(sensor, sensor)
    wires, halls, rev = v.pop("wires", "ABC"), v.pop("halls", "ABC"), v.pop("reversed", 0)
    for leg, phase in zip("abc", wires):
        cfg["wire_" + leg] = "ABC".index(phase)
    cfg.update(sensor=sensor, sensor_rev=rev)
    # the direction a correct alignment finds (1 CW, -1 CCW) for the simulator's sensors, motor wired straight
    direction = 1 if sensor == 0 or 4 <= sensor <= 8 else -1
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
    if sensor == 8:  # the whole range of the ADC for one turn
        cfg.update(pin_mag_analog=15, an_lo=0, an_hi=1024)
    if sensor in (6, 7):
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
    if v.get("lin_pp") == "pp":
        v["lin_pp"] = v["pp"]
    if "dead_time" in v:  # 6PWM driver: dead time made by the timer (hardware) or by the code (software)
        cfg.update(SIX_PWM_PINS, six_pwm=1, six_pwm_software=int(v.pop("dead_time") == "software"))
    for k in ("modulation", "modulation_align"):
        if k in v:
            v[k] = MODULATIONS[v[k]]
    if "mcu_wiring" in v:  # current sense on an STM32: pins and timer, sketches/targeted_stm32_adc
        v["wiring"] = MCU_WIRINGS.index(v.pop("mcu_wiring"))
    if "analog_use" in v:  # sketches/targeted_stm32_inline
        v["use"] = ANALOG_USES.index(v.pop("analog_use"))
    if "mcu_sensor" in v:  # sketches/targeted_stm32_sensors
        v["use"] = MCU_SENSORS.index(v.pop("mcu_sensor"))
    if "gd32_use" in v:
        v["use"] = GD32_USES.index(v.pop("gd32_use"))
    if "bus_sensor" in v:  # sketches/targeted_stm32_bus
        v["use"] = BUS_SENSORS.index(v.pop("bus_sensor"))
    if "serial_use" in v:  # sketches/targeted_stm32_serial
        v["use"] = SERIAL_USES.index(v.pop("serial_use"))
    for k in ("protection", "watchdog_use"):  # sketches/targeted_stm32_protect
        if k in v:
            v["use"] = PROTECTIONS.index(v.pop(k))
    if "pwm_signal" in v:  # sketches/targeted_stm32_pwm_input
        v["use"] = PWM_SIGNALS.index(v.pop("pwm_signal"))
    if "chip_numbers" in v:  # sketches/targeted_chip_numbers
        v["use"] = CHIP_NUMBERS.index(v.pop("chip_numbers"))
    if "chip_use" in v:  # sketches/targeted_avr_motor: its pins, and what is connected
        use = v.pop("chip_use")
        pwm = (9, 10, 11) if "timer0" not in use else (9, 4, 13) if mega else (9, 5, 6)
        cfg.update(zip(("pwm_a", "pwm_b", "pwm_c"), pwm), use=CHIP_USES.index(use), inline=int("current" in use))
        cfg.update({"hall_a": 2, "hall_b": 3, "hall_c": 18} if "halls" in use else {"enc_a": 2, "enc_b": 3, "ppr": 500})
    if "chip_sensor" in v:
        v["use"] = CHIPS.index(v.pop("chip_sensor"))
    if "gate_driver" in v:  # DRV8316_6PWM
        chip, _, pwm = v.pop("gate_driver").partition("_")
        v.update(use=GATE_DRIVERS.index(chip), six=int(pwm == "6PWM"), **(SIX_PWM_PINS if pwm == "6PWM" else {}))
    if "registers_by" in v:
        v["use"] = DRIVER_COMMS.index(v.pop("registers_by"))
    if "small_class" in v:
        v["use"] = SMALL_CLASSES.index(v.pop("small_class"))
    if "esp32_pwm" in v:
        v["use"] = ESP32_PWM.index(v.pop("esp32_pwm"))
    if "esp32_current" in v:
        v["use"] = ESP32_CURRENT.index(v.pop("esp32_current"))
    if "mcu_motors" in v:  # two motors on one STM32, sketches/targeted_stm32_two_motors
        v["wiring"] = MCU_MOTORS.index(v.pop("mcu_motors"))
    if "group" in v:
        v["group"] = GROUPS[v["group"]]
    cfg.update(v)
    if cfg.get("cs"):  # the sensor alignment is skipped with the true zero (magnetic sensor, motor wired straight)
        cfg["true_zero"] = (cfg["pp"] * 2 * math.pi * cfg.get("mag_offset", 0.1)) % (2 * math.pi)
    return cfg


def drivers_of(f, settings):
    """Folders of Arduino-FOC-drivers compiled with the sketch. STM32HWEncoder does not compile with the STM32 Arduino core 3 (docs/known-bugs.yaml): left
    out of the program of the other sensors."""
    if stm32core.MAJOR >= 3 and not settings.get("mcu_sensor", "hw_encoder").startswith("hw_encoder"):
        return []
    return f.get("drivers", [])


def expand(spec):
    motors = load("motors.yaml")["motors"]
    cases = []
    for fam, f in spec["families"].items():
        if f.get("examples"):  # sketches of the library itself
            cases += utility_examples.cases(fam, load(f["examples"]), motors, dict(spec["settings"]["model"], **f.get("set") or {}))
            continue
        for motor in f["motors"]:
            m = spec["motors"][motor]
            for values in itertools.product(*f["axes"].values()):
                axes = dict(zip(f["axes"], values))
                board = axes.get("mcu")  # a processor with its own code (suite/build.py: BOARD_ARCH, ESP32_ARCH; suite/avr.py)
                settings = dict(motors[m["model"]]["model"], **spec["settings"]["model"])
                settings.update(m["set"])
                settings.update(f.get("set") or {})
                settings.update((k, x) for k, x in axes.items() if k != "mcu")
                settings.update(mega=int(board == "mega"))
                tag = "_".join(str(x) if isinstance(x, str) else "%s%g" % (k, x) for k, x in axes.items())
                cid = "%s/%s" % (fam, tag) if f.get("sketch") else "%s/%s/%s" % (fam, motor, tag)
                cases.append({"id": cid, "family": fam, "motor": motor, "axes": axes, "cfg": wiring(settings),
                              "sketch": f.get("sketch", "targeted"), "arch": board or f.get("arch", "64"), "drivers": drivers_of(f, settings), "needs": f.get("needs")})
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
        # these programs turn the motor in setup(): the clock is free there too, as it is in loop() (docs/false-alarms.md)
        for k, v in sorted({"clock_free": 1, **case["cfg"]}.items()):
            f.write("%s=%r\n" % (k, float(v)))
        f.write("".join(x + "\n" for x in case.get("lines", [])))
    checks, code = [], None
    if not os.path.exists(exe):
        with open(exe + ".error") as f:
            error = f.read()
        case.update(checks=[(False, "compiles", error)], status="fail", serial="", dir=d, messages=[])
        return case
    try:
        code = subprocess.run([exe, cfg, d], capture_output=True, timeout=timeout,
                              env=dict(os.environ, SIM_TIMED_SERIAL="1") if "example" in case else None).returncode
    except subprocess.TimeoutExpired:
        checks.append((False, "run", "stopped after %g s of computing (endless loop?)" % timeout))
    log = ""
    if os.path.exists(os.path.join(d, "serial.log")):
        log = open(os.path.join(d, "serial.log"), errors="replace").read()
    if "example" in case and code is not None:
        checks += utility_examples.judge(case, d, code)
        code = None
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
    c["chance"] = {n for _, n, _ in c["checks"] for k in listed for p in k.get("chance") or [] if fnmatch.fnmatchcase(n, p)}
    if not listed:
        return
    failed = [n for ok, n, _ in c["checks"] if not ok]
    hit = [next((k for k in listed if fnmatch.fnmatchcase(n, k.get("check", "*"))), None) for n in failed]
    if not failed:
        if listed[0].get("passing") != "some":
            c.update(status="fixed", known=listed[0]["about"])
    elif None not in hit:
        c.update(status="known bug", known="; ".join(dict.fromkeys(k["about"] for k in hit)))


def compare(c, dev):
    """Adds the result of the same case on the reference library (dev). A known bug excuses only what fails there too."""
    before = {n for ok, n, _ in dev["checks"] if not ok}
    now = {n for ok, n, _ in c["checks"] if not ok}
    chance = c.get("chance") or set()  # passes or fails with the instant of the start, on dev too: neither broken nor repaired
    c["dev"] = dev["checks"]
    if c["status"] == "known bug" and now - before - chance:
        c["status"] = "fail"
    elif not now and before - chance:
        c["status"] = "fixed"
        c["known"] = c["known"] or "failed before: " + ", ".join(sorted(before))


def changed_checks(c, family):
    """The checks of a case that dev passes and that fail now, and the opposite: a case with several checks can fail on both
    and still be better or worse. Not `broken` when the checks are steps that stop at the first wrong one: an error
    reported sooner is not a new one."""
    dev, now = ({n: all(ok for ok, m, _ in x if m == n) for _, n, _ in x} for x in (c.get("dev") or [], c["checks"]))
    chance = c.get("chance") or set()
    return {"broken": [] if family.get("columns") and not family.get("no_motor") else
            [n for n, ok in now.items() if not ok and dev.get(n) and n not in chance],
            "repaired": [n for n, ok in now.items() if ok and dev.get(n) is False and n not in chance]}


def first_failure(c):
    return "; ".join("%s: %s" % (n, d) for ok, n, d in c["checks"] if not ok)


def steps(checks, columns):
    """{column: pass, fail, or None: not reached} for one case. A failure outside the listed checks (setup that never
    returns, crash) counts for the first step that has no result yet."""
    res = {}
    for name, pats in columns.items():
        hit = [ok for ok, n, _ in checks if any(fnmatch.fnmatchcase(n, p) for p in pats)]
        res[name] = None if not hit else "pass" if all(hit) else "fail"
    listed = [p for pats in columns.values() for p in pats]
    if any(not ok and not any(fnmatch.fnmatchcase(n, p) for p in listed) for ok, n, _ in checks):
        res[next((k for k, v in res.items() if v is None), list(res)[-1])] = "fail"
    return res


def anchor(section, name):
    """Anchor of a column of the report in docs/targeted.md: position, "angle at rest" -> position-angle-at-rest."""
    return section + "-" + re.sub(r"[^a-z0-9]+", "-", name.lower()).strip("-")


def doc_help(page="targeted.md"):
    """{anchor: short text} from the tables of docs/<page>: the second cell of the row that holds the anchor."""
    res = {}
    with open(os.path.join(ROOT, "docs", page), encoding="utf-8") as f:
        for line in f:
            names = re.findall(r'<a name="([^"]+)"></a>', line)
            cells = line.split(" | ")
            text = re.sub(r"\[([^]]*)\]\([^)]*\)|[`*]", r"\1", cells[1]).strip(" |\n") if len(cells) > 1 else ""
            res.update((n, text) for n in names)
    return res


def doc_link(target, name, helps, page="targeted.md"):
    """A title of the report: a link to its explanation, which starts under the mouse. Without one: the name alone."""
    if target not in helps:
        return name
    url = rep.sources() + "docs/" + page
    tip = ' title="%s"' % html.escape(helps[target]).replace("|", "&#124;") if helps[target] else ""
    return '<a href="%s#%s"%s>%s</a>' % (url, target, tip, name)


def step_rows(cases, columns):
    """Table rows of one family: (case, motors, cells). Motors with the same results share a row."""
    rows = {}
    for c in cases:
        now, dev = steps(c["checks"], columns), steps(c.get("dev") or [], columns)
        absent = ["phase " + x for x in "ABC" if c["cfg"].get("cs") and "pin_cs_" + x.lower() not in c["cfg"]]
        # no sensor on that leg: empty, unless the library reads that phase all the same (sensor given to the wrong phase)
        cells = ["" if k in absent and not now[k] else rep.cell(now[k], dev[k]) for k in columns]
        name = " | ".join("`%s`" % x for x in c["axes"].values())
        rows.setdefault((name, tuple(cells)), []).append(c["motor"])
    return [(name, motors, cells) for (name, cells), motors in rows.items()]


KINDS = ["usual", "0", "one 0", "negative", "negative angle", "small", "large", "very large", "sector limit", "several turns", "infinite",
         "NaN", "after NaN", "accuracy",
         "slow", "standstill", "long standstill", "reversal", "vibration", "sensor reversed", "high speed", "large steps", "zero crossing", "many turns",
         "negative turns", "clock overflow", "fast loop", "slow loop"]  # order of the columns


def accuracy_values(checks):
    """{function: {largest error, mean error: (number, unit, rest of the text)}} (Accuracy in sketches/targeted_limits)."""
    res = {}
    for _, n, d in checks:
        m = re.match(r"(.*): (largest error|mean error) \[accuracy\]$", n)
        v = re.match(r"(\S+) (\S+?),? (.*)$", d)
        if m and v:
            res.setdefault(m.group(1), {})[m.group(2)] = v.groups()
    return res


def accuracy_text(now, dev, which):
    """One error for the report: 0.016 %, or dev -> this version when they differ."""
    unit = {"deg": "°"}.get(now[which][1], " " + now[which][1])
    a, b = (dev or now)[which][0], now[which][0]
    return "%s%s" % (b if a == b else "%s → %s" % (a, b), unit)


def accuracy_notes(cases):
    """Lines under the table: what the column "accuracy" shows, and for each function the mean error and the worst input."""
    now = accuracy_values([x for c in cases for x in c["checks"]])
    dev = accuracy_values([x for c in cases for x in c.get("dev") or []])
    if not now:
        return []
    out = ["", "Accuracy: largest difference with the true mathematical function over the whole range of use%s." % (
        " (dev → this version when they differ)" if dev else ""), "",
        "<details><summary>Accuracy: mean error, and where the largest one is</summary>", ""]
    for f, v in now.items():
        line = "- %s: mean %s; largest %s, %s" % (f, accuracy_text(v, dev.get(f), "mean error"),
                                                  accuracy_text(v, dev.get(f), "largest error"), v["largest error"][2])
        before = dev.get(f, v)["largest error"]
        out.append(line + ("; on dev %s" % before[2].split(" (")[0] if before != v["largest error"] else ""))
    return out + ["", "</details>"]


def math_rows(cases):
    """Rows (function, cells by kind of value) from the names of the checks: function[: what] [kind]."""
    now, dev = {}, {}
    for c in cases:
        for checks, res in ((c["checks"], now), (c.get("dev") or [], dev)):
            for ok, n, _ in checks:
                m = re.match(r"(.*?)(?:: .*?)? \[(.*)\]$", n)
                key = (m.group(1), m.group(2)) if m else (c["id"], KINDS[0])
                res[key] = "fail" if not ok or res.get(key) == "fail" else "pass"
    kinds = [k for k in KINDS if any(k == x for _, x in now)] + sorted({k for _, k in now} - set(KINDS))
    err, err_dev = (accuracy_values([x for c in cases for x in c.get(w) or []]) for w in ("checks", "dev"))

    def text(f, k):
        mark = rep.cell(now[f, k], dev.get((f, k)))
        return accuracy_text(err[f], err_dev.get(f), "largest error") + " " + mark if k == "accuracy" and f in err else mark
    return kinds, [(f, [text(f, k) if (f, k) in now else "" for k in kinds]) for f in dict.fromkeys(f for f, _ in now)]


def block(fam, f, cases, spec):
    """One foldable part of the report: open when a case fails unexpectedly."""
    n = {s: sum(c["status"] == s for c in cases) for s in ("pass", "fail", "known bug", "fixed")}
    helps = doc_help()
    section = f.get("columns") or f.get("section") or fam

    def titles(names, where=section):
        return [doc_link(anchor(where, x), x, helps) for x in names]
    about = ["%d %s" % (n[s], label) for s, label in (("fail", "failed"), ("known bug", "known bugs"), ("fixed", "fixed")) if n[s]]
    if f.get("columns"):
        what = "%d cases" % len(cases)
        columns = spec["columns"][f["columns"]]
        rows = step_rows(cases, columns)
        same = [r for r in rows if all(x in ("✅", "") for x in r[2])]
        axes = [spec["labels"].get(x, x) for x in f["axes"]]
        motor = [] if f.get("no_motor") else ["motor"]
        table = ["| " + " | ".join(titles(axes + motor, "case") + titles(columns)) + " |",
                 "|" + "---|" * (len(axes) + len(motor) + len(columns))]
        if len(same) < len(rows):   # the cases without any failure: one row
            rows = [r for r in rows if r not in same]
        else:
            same = []
        table += ["| %s |" % " | ".join([name] + [", ".join(motors)][:len(motor)] + list(cells)) for name, motors, cells in rows]
        if same:
            table.append("| **%d others** |%s %s |" % (sum(len(r[1]) for r in same), " |" * (len(axes) + len(motor) - 1), " | ".join(same[0][2])))
    else:
        kinds, rows = math_rows(cases)
        what = "%d functions" % len(rows)
        bad = sum(any("❌" == x[-1:] for x in cells) for _, cells in rows)
        about = ["%d with a %s" % (bad, "failure" if n["fail"] else "known bug")] if bad else []
        table = ["| function | " + " | ".join(titles(kinds)) + " |", "|---|" + "---|" * len(kinds)]
        table += ["| %s | %s |" % (name, " | ".join(cells)) for name, cells in rows]
    icon = "❌" if n["fail"] else "✅"
    out = ["<details%s><summary>%s <b>%s</b>: %s, %s</summary>" % (
        " open" if n["fail"] else "", icon, f.get("title", fam), what, ", ".join(about) or "all passed"), "",
        "%s (%s)" % (f["about"], doc_link(section, "<code>%s</code>" % fam, helps)), ""]
    out += table + ([] if f.get("columns") else accuracy_notes(cases))
    for c in cases:
        for known in [c["known"]] if c["status"] in ("known bug", "fixed") else []:
            line = "- %s: %s" % (c["status"], known)
            if line not in out:
                out += ([""] if not out[-1].startswith("- ") else []) + [line]
    notes = [(n, d[7:]) for c in cases for ok, n, d in c["checks"] if ok and d.startswith("noted: ")]
    if notes:
        out += ["", "<details><summary>Noted: what comes out for an input without a right answer, not a failure</summary>", ""]
        out += ["- %s: %s" % n for n in notes] + ["", "</details>"]
    failed = [c for c in cases if c["status"] == "fail"]
    if failed:
        out += ["", "<details><summary>What was measured</summary>", ""]
        for c in failed:
            out.append("- `%s`: %s" % (c["id"], first_failure(c)))
            if c["messages"]:
                out.append("  - the library said: %s" % "; ".join(m.strip() for m in c["messages"][:6]))
        out += ["", "</details>"]
    return out + ["", "</details>", ""]


def report(cases, spec, lib, wall, ref=None):
    n = {s: sum(c["status"] == s for c in cases) for s in ("pass", "fail", "known bug", "fixed")}
    head = "%d cases: %d passed, %d failed, %d known bugs" % (len(cases), n["pass"] + n["fixed"], n["fail"], n["known bug"])
    if n["fixed"]:
        head += ", %d fixed" % n["fixed"]
    out = ["# Targeted tests", "", "Library %s (`%s`)%s, %.0f s." % (
        lib["label"], library.short(lib["sha"]), ", compared with %s (`%s`)" % (ref["label"], library.short(ref["sha"])) if ref else "", wall), "", "**%s**" % head]
    out += rep.legend(ref and ref["label"])
    for fam, f in spec["families"].items():
        cs = [c for c in cases if c["family"] == fam]
        if cs:
            out += block(fam, f, cs, spec)
    out += ["One case again: `python3 suite/targeted.py --lib %s --filter '<case>' -v`" % lib["label"], ""]
    return head, "\n".join(out)


def no_build(out, lib, err):
    """The library (or a test sketch with it) does not compile: no case can run, the report says so."""
    os.makedirs(out, exist_ok=True)
    print("does not compile, no case run:\n" + err)
    with open(os.path.join(out, "report.md"), "w") as f:
        f.write("# Targeted tests\n\nLibrary %s (`%s`)\n\n**Does not compile: no case was run.**\n\n```\n%s\n```\n" % (
            lib["label"], lib["sha"], err[:3000]))
    return 1


def play(cases, lib, out, a, drivers=None):
    """Builds the library and plays the cases with it. Returns the compiler error, None when they ran."""
    exes, errors, objs = {}, {}, {}
    own = {c["sketch"]: c["example"] for c in cases if "example" in c}  # sketches of the library
    program = lambda c: (c["sketch"], c["arch"], tuple(c["drivers"]))  # drivers: folders of Arduino-FOC-drivers, for the sketches that use them
    drivers = library.resolve(drivers or a.drivers, os.path.join(ROOT, ".cache"))["path"] if any(c["drivers"] for c in cases) else None
    programs = sorted({program(c) for c in cases})
    for key in programs:
        sk, arch, folders = key
        exes[key] = os.path.join(out, "bin", sk + ("-" + arch if arch in build.OWN_CODE or arch in avr.BOARDS or arch == "stm32-nofpu" else "") +
                                  ("-no-drivers" if not folders and any(p[:2] == key[:2] and p[2] for p in programs) else ""))
        for f in (exes[key], exes[key] + ".error"):
            if os.path.exists(f):
                os.remove(f)
        try:
            ino, defines = os.path.join(ROOT, "sketches", sk, sk + ".ino"), None
            if sk in own:
                ino, defines = utility_examples.prepare(lib["path"], own[sk], exes[key]), own[sk].get("defines")
            cache = os.path.join(ROOT, ".cache", "build-targeted")
            if arch in avr.BOARDS:
                if arch not in objs:
                    objs[arch] = avr.build_library(lib["path"], cache, a.jobs, lib["repo"] != "local", arch)
                err = avr.build_sketch(lib["path"], ino, objs[arch][0], exes[key], arch)
            else:
                if arch not in objs:
                    objs[arch] = build.build_library(lib["path"], cache, a.jobs, reuse=lib["repo"] != "local", arch=arch)
                err = build.build_example(lib["path"], ino, objs[arch][0], exes[key], arch, drivers if folders else None, folders, defines)
        except utility_examples.Missing as e:
            err = str(e)
        except stm32core.NotFetched as e:  # no network: only the cases that need the code of ST or of Espressif fail
            objs.setdefault(arch, ([], {}))
            err = str(e)
        if err:
            # a library file that does not compile is left out: its error is the cause, the link error only follows
            errors[key] = "\n".join(e["text"] for e in objs[arch][1].values()) or "%s: %s" % (own[sk]["path"] if sk in own else "sketches/" + sk, err)
            os.makedirs(os.path.dirname(exes[key]), exist_ok=True)
            with open(exes[key] + ".error", "w") as f:
                f.write(build.build_error(errors[key], lib["path"])["line"])
    if len(errors) == len(exes) or any(failed for arch, (_, failed) in objs.items() if arch != "32" and arch not in build.OWN_CODE and arch not in avr.BOARDS) and errors:
        return next(iter(errors.values()))
    # one sketch or one STM32 alone that does not compile, or no 32 bit compiler on this computer: its cases fail, the others run
    with ThreadPoolExecutor(a.jobs) as ex:
        list(ex.map(lambda c: run_case(c, exes[program(c)], out, a.timeout), cases))
    return None


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--lib", default="dev", help="library to test (see suite/library.py): dev, pull/N, owner/repo@ref, a path")
    ap.add_argument("--against", default="dev", help="library to compare with, played in the same run; none: no comparison. "
                    "Nothing is played twice when it is the tested library")
    ap.add_argument("--drivers", default=run_suite.DEFAULT_DRIVERS, help="Arduino-FOC-drivers version, for the observer and the SmoothingSensor")
    ap.add_argument("--against-drivers", help="Arduino-FOC-drivers version to compare with (default: the same)")
    ap.add_argument("--filter", default="*", help="only the case ids matching this glob; several separated by commas")
    ap.add_argument("--list", action="store_true", help="list the cases and stop")
    ap.add_argument("--out", default=os.path.join(ROOT, "out", "targeted"))
    ap.add_argument("--jobs", type=int, default=os.cpu_count() or 2)
    ap.add_argument("--timeout", type=float, default=60, help="longest computing time of one case [s] (up to 13 on a computer, more on a slow GitHub machine)")
    ap.add_argument("--build", choices=list(build.BUILDS), default="computer", help=build.BUILD_HELP)
    ap.add_argument("-v", action="store_true", help="print every check")
    a = ap.parse_args()
    spec = load("targeted.yaml")
    pats = a.filter.split(",")
    cases = [c for c in expand(spec) if any(fnmatch.fnmatchcase(c["id"], p) for p in pats)]
    for c in cases:
        if c["arch"] not in avr.BOARDS:  # the program of an Uno or a Mega is the same everywhere
            c["arch"] = build.arch_of(a.build, c["arch"])
    if not cases:
        print("no case matches %r (--list shows them)" % a.filter)
        return 2
    if a.list:
        print("\n".join(c["id"] for c in cases))
        return 0
    if avr.missing() and any(c["arch"] in avr.BOARDS for c in cases):
        print("the %d cases of the Arduino Uno and Mega are left out, %s" % (sum(c["arch"] in avr.BOARDS for c in cases), avr.missing()))
        cases = [c for c in cases if c["arch"] not in avr.BOARDS]
        if not cases:
            return 2
    t0 = time.time()
    os.makedirs(a.out, exist_ok=True)
    verdicts.clear(a.out)
    lib = library.resolve(a.lib, os.path.join(ROOT, ".cache"))
    missing = [c for c in cases if c.get("needs") and not os.path.exists(os.path.join(lib["path"], c["needs"]))]
    if missing:
        print("%d cases left out, this version of the library has no %s" % (len(missing), missing[0]["needs"]))
        cases = [c for c in cases if c not in missing]
        if not cases:
            return 2
    err = play(cases, lib, a.out, a)
    if err:
        verdicts.write(a.out, "targeted", lib, a.build, {c["id"]: ("fail", "does not compile") for c in cases})
        return no_build(a.out, lib, err)
    for c in cases:
        judge_known(c, [k for k in spec.get("known_bugs") or [] if (k.get("processor") != "arm" or build.on_arm(a.build)) and k.get("core", 0) in (0, stm32core.MAJOR)])
    ref = None if a.against in ("", "none") else library.resolve(a.against, os.path.join(ROOT, ".cache"))
    if ref and ref["path"] == lib["path"] and a.against_drivers in (None, a.drivers):  # one folder per commit; the sha of a local copy may be that of another repository
        ref = None
    if ref:
        before = [dict(c) for c in cases]
        err = play(before, ref, os.path.join(a.out, "against"), a, a.against_drivers)
        if err:
            print("no comparison, %s does not compile:\n%s" % (ref["label"], err))
            ref = None
        else:
            for c, dev in zip(cases, before):
                compare(c, dev)
    head, text = report(cases, spec, lib, time.time() - t0, ref)
    with open(os.path.join(a.out, "report.md"), "w") as f:
        f.write(text)
    with open(os.path.join(a.out, "results.json"), "w") as f:
        json.dump({"library": lib, "cases": [dict({k: c.get(k) for k in ("id", "status", "known", "checks", "messages", "t")},
                                                  dev_failed=[n for ok, n, _ in c.get("dev") or [] if not ok],
                                                  **changed_checks(c, spec["families"][c["family"]]))
                                             for c in cases]}, f, indent=1)
    verdicts.write(a.out, "targeted", lib, a.build, {c["id"]: (c["status"], c.get("known") if c["status"] != "fail" else first_failure(c))
                                                     for c in cases})
    for c in cases:
        if a.v:
            print("%s  %s" % (c["status"], c["id"]))
            for ok, name, detail in c["checks"]:
                print("    %s %s | %s" % ("ok  " if ok else "FAIL", name, detail))
            for m in c["messages"]:
                print("    > " + m.strip())
        elif c["status"] == "fail":
            print("  FAIL  %s: %s" % (c["id"], first_failure(c)))
    print("library %s%s, %.0f s\n%s  ->  %s" % (
        lib["label"], " compared with " + ref["label"] if ref else "", time.time() - t0, head, os.path.relpath(os.path.join(a.out, "report.md"))))
    return 1 if any(c["status"] == "fail" for c in cases) else 0


if __name__ == "__main__":
    verdicts.run(main)
