"""The scenarios of fight.py: values of the robot, its battery and motors, and what happens to them.

Nothing here was measured on a robot. Motor values: LCR meter, back-EMF and coast-downs on a test bench. MOSFETs and
battery protection boards: data sheets (docs/power.md). The rest is marked "assumed".
"""
import math

DRIVERS = "simplefoc/Arduino-FOC-drivers@1f67e02e685118fff8442669157e21a4aee13b5c"
# wheel: a loop of 505 us, measured on an STM32F103 (64 MHz, no FPU); wheel_fast: 200 us, to see what a faster loop brings
SKETCHES = {"wheel": ("fight_wheel", {"BANDWIDTH": 100}), "wheel_fast": ("fight_wheel", {"BANDWIDTH": 200}),
            "weapon_hall": ("fight_weapon", {"SENSORLESS": 0}), "weapon_observer": ("fight_weapon", {"SENSORLESS": 1})}

# STP110N8F6 (80 V, 6.5 mOhm at most): on the schematic of a first generation hoverboard board
COMMON = {"rec_dt": 1e-3, "heat": 1, "rds": 0.0065, "vbr": 80, "isink": 1000, "model_div": 16, "setup_max": 60,
          "pin_en": 8, "pin_hall_a": 2, "pin_hall_b": 3, "pin_hall_c": 4, "pin_cs_a": 14, "pin_cs_b": 16,
          "cs_vref": 3.3, "cs_mid": 1.65,
          # bus voltage measurement: 100 us filter, 2 counts of noise, 50 mA for the electronics of the board (assumed)
          "pin_vbus": 17, "vbus_div": 20, "vbus_tau": 1e-4, "vbus_noise": 2, "iaux": 0.05}

HUB = {"pp": 15, "R": 0.155, "Ld": 0.358e-3, "Lq": 0.43e-3, "kv": 17.17, "J": 5.8e-3, "tc": 0.17, "B": 3e-3,
       "iaux": 0.025, "pwm": 16000, "td": 0.89e-6, "loop_us": 505, "cs_gain": 0.0288}
MASS, RADIUS = 13.6, 0.0825  # [kg] heaviest robot of the class, [m] 6.5 inch wheel
BODY = {"jbody": MASS / 2 * RADIUS ** 2}  # two driven wheels
GRIP = {"low": 0.7 * 0.7 * MASS * 9.81 / 2 * RADIUS,   # assumed: friction 0.7, 70 % of the weight on the driven wheels
        "high": 1.0 * 1.0 * MASS * 9.81 / 2 * RADIUS}  # assumed: friction 1, all of it

WEAPON = {"pp": 7, "R": 0.030, "Ld": 9.5e-6, "Lq": 16e-6, "kv": 294, "tc": 0.0162, "B": 0, "cog": 0.0138, "ncog": 14,
          "pwm": 25000, "td": 0.8e-6, "loop_us": 50, "cs_gain": 0.012, "vbus_div": 24.2}
J_ROTOR = 8.3e-5
W0 = 294 * 36 * math.pi / 30  # speed at 36 V without load [rad/s]
DISCS = {"300J": 0.5e-3, "1kJ": 1.6e-3, "2kJ": 3.2e-3}  # [kg m^2], energy at W0; steel disc of 160 mm: 0.16, 0.5, 1 kg

# battery: 10 cells in series. Full 42 V, nominal 36 V. Protection boards of docs/power.md
BMS = {"bms30": {"bms_idis": 30, "bms_tdis": 0.01, "bms_vmax": 42.5, "bms_tvmax": 1, "bms_vmin": 25, "bms_tvmin": 0.1},
       "bms60": {"bms_idis": 60, "bms_tdis": 0.1, "bms_idis2": 120, "bms_tdis2": 0.01, "bms_ichg": 24, "bms_tchg": 0.5,
                 "bms_vmax": 42.5, "bms_tvmax": 1, "bms_vmin": 27, "bms_tvmin": 1},
       "nobms": {}}


# assumed: a hot day, a worn board, poor contact with the heatsink (rds: what the current sense of one board suggests)
WORST = {"rds": 0.011, "rth_jc": 1.1, "rth_cs": 3, "rth_sa": 10, "cth_s": 20, "sw_on": 800e-9, "sw_off": 300e-9, "tamb": 40}


def battery(bms, v, motors, cbus=1e-3, r=0.15):
    """motors: this many of the simulated motor do the same thing on the same battery."""
    b = {k: x / motors if k in ("bms_idis", "bms_idis2", "bms_ichg") else x for k, x in BMS[bms].items()}
    return dict(b, vbus=v, cbus=cbus / motors, rsup=r * motors)


def wheel_mode(name):
    """Commands of a type of control, full throttle, reverse, stop."""
    kind, amps = name.split("_")
    if kind == "voltage":
        return ["MT0", "MC0", "MLU" + amps], "M" + amps, "M-" + amps, "M0"
    if kind == "torque":
        return ["MC0", "MLC" + amps], "M" + amps, "M-" + amps, "M0"
    return ["MC1", "MLC" + amps], "M60", "M-60", "M0"


# A whole fight in one run: (start [s], what happens, [(time, command or fault)]). RUN: motor on again after ME0
FIGHT = [
    (0.1, "full throttle", []),
    (2.0, "reverse, forward", [(2.0, "REV"), (3.0, "GO")]),
    (4.0, "hits a wall, pushes 1.5 s", [(4.0, "!wall=1"), (5.5, "!wall=0")]),
    (6.5, "wheel jammed 3 s in reverse", [(6.5, "REV"), (7.5, "!load=500"), (10.5, "!load=0")]),
    (11.5, "thrown in the air, lands reversed", [(11.5, "GO"), (12.5, "!grip=0"), (12.9, "REV"), (13.3, "!grip=%.3f" % GRIP["high"])]),
    (14.5, "radio lost 0.3 s, restart while rolling", [(14.5, "ME0"), (14.8, "RUN")]),
    (16.5, "battery contact lost 20 ms, pushing a wall", [(16.5, "GO"), (17.0, "!wall=1"), (17.3, "!battery_open=1"), (17.32, "!battery_open=0"), (17.6, "!wall=0")]),
    (18.5, "battery contact lost 20 ms, braking", [(18.5, "REV"), (18.51, "!battery_open=1"), (18.53, "!battery_open=0")]),
    (20.5, "hall wire open 0.5 s", [(20.5, "!hall_open=a"), (21.0, "!hall_open=none")]),
    (22.5, "motor wire open 0.3 s, reversing", [(22.5, "GO"), (22.55, "!phase_open=a"), (22.85, "!phase_open=none")]),
    (24.5, "stop", [(24.5, "STOP")]),
]


def scenarios():
    out = {}

    def wheel(name, mode, events, bms="nobms", v=42, tsim=5, grip="high", tag="", extra={}, **more):
        setup, go, rev, stop = wheel_mode(mode)
        steps = [(0.01 * k, c) for k, c in enumerate(setup)] + [(0.1, go)]
        steps += [(t, {"REV": rev, "GO": go, "STOP": stop}.get(c, c)) for t, c in events]
        g = {"grip": GRIP[grip]}
        out["wheel/%s/%s/%s%s" % (name, mode, bms, tag)] = {
            "sketch": "wheel_fast" if extra.get("loop_us", 505) < 505 else "wheel", "motors": 2, "tsim": tsim, "steps": steps, "event": next((t for t, c in events if c[0] not in "VTZN"), 0),
            "model": dict(HUB, **BODY, **g, **battery(bms, v, 2, **more), **extra)}

    modes = ["torque_15", "torque_30", "velocity_15", "velocity_30", "voltage_20"]
    for m in modes:
        for b in BMS:
            wheel("start", m, [], b)
            if b == "bms30" and not m.endswith("15"):  # it opens during the start already
                continue
            wheel("wall", m, [(2.5, "!wall=1")], b)
            wheel("jam", m, [(2.5, "!load=500")], b)
            wheel("reverse", m, [(2.5, "REV")], b)
            wheel("air", m, [(0.8, "!grip=0"), (1.8, "!grip=%.3f" % GRIP["high"])], b)
        wheel("stop", m, [(2.5, "STOP")], "bms60")
        wheel("disable", m, [(2.5, "ME0")], "bms60")
        wheel("unplug_drive", m, [(2.5, "!battery_open=1")])
        wheel("hall_wire", m, [(2.5, "!hall_open=a")])
        wheel("jam_30s", m, [(1.0, "!load=500")], tsim=31)
        wheel("jam_30s", m, [(1.0, "!load=500")], tsim=31, tag="/worst", extra=WORST)
        for c in (0.5e-3, 1e-3, 2e-3):  # the plug comes off, then the driver reverses
            wheel("unplug_reverse", m, [(2.5, "!battery_open=1"), (2.501, "REV")], cbus=c, tag="/%.1fmF" % (c * 1e3))

        # the same, but the firmware watches the bus and switches the driver off 2 ms later (54 V)
        wheel("unplug_reverse", m, [(2.5, "!battery_open=1"), (2.501, "REV"), (2.503, "ME0")], tag="/driver_off")

        fast = {"tag": "/fast", "extra": {"loop_us": 200}}
        wheel("start", m, [], "bms60", **fast)
        wheel("jam", m, [(2.5, "!load=500")], **fast)
        wheel("reverse", m, [(2.5, "REV")], "bms60", **fast)
        wheel("hall_wire", m, [(2.5, "!hall_open=a")], **fast)
        wheel("unplug_reverse", m, [(2.5, "!battery_open=1"), (2.501, "REV")], **fast)

    # brake resistor on an external circuit, for both wheels together; the bus of a full battery reaches 47 V alone
    for m in ("torque_30", "velocity_15", "velocity_30"):
        for r in (0.5, 1, 1.5, 2, 3, 4):
            wheel("unplug_reverse", m, [(2.5, "!battery_open=1"), (2.501, "REV")], tag="/brake%g" % r,
                  extra={"rbrake": 2 * r, "vbrake": 50})
        wheel("supply_reverse", m, [(2.5, "REV")], v=36, tag="/none", extra={"isink": 0})
        for r in (1, 2, 3):
            wheel("supply_reverse", m, [(2.5, "REV")], v=36, tag="/brake%g" % r,
                  extra={"isink": 0, "rbrake": 2 * r, "vbrake": 40})

    # the bus guard of fight/sketches/bus_guard.h. Battery lost while the braking current already flows: the worst case
    def guard(cut, taper=0, zero=0):
        return [(1.0 + 0.01 * k, c) for k, c in enumerate(["T%g" % (taper or cut - 2), "Z%g" % zero, "V%g" % cut])]
    modes_g = {"none": ([], {}), "cut": (guard(50), {}), "both": (guard(50, 46, 49), {}), "wd": (guard(50), {"wd_v": 50}),
               "wd_both": (guard(50, 46, 49), {"wd_v": 50}), "wd56": (guard(56), {"wd_v": 56})}
    for m in ("torque_15", "torque_30", "velocity_15", "velocity_30"):
        for g, (cmds, x) in modes_g.items():
            for lp in ({}, {"loop_us": 200}):
                for ms in (5, 15):
                    wheel("lost_braking", m, cmds + [(2.5, "REV"), (2.5 + ms / 1e3, "!battery_open=1")],
                          tag="/%dms/guard_%s%s" % (ms, g, "/fast" if lp else ""), extra=dict(x, **lp))
            if g in ("wd", "wd_both"):  # nothing to protect: must not cut
                for name, ev in {"start": [], "reverse": [(2.5, "REV")], "stop": [(2.5, "STOP")], "jam": [(2.5, "!load=500")],
                                 "air": [(0.8, "!grip=0"), (1.8, "!grip=%.3f" % GRIP["high"])], "hall_wire": [(2.5, "!hall_open=a")]}.items():
                    wheel(name, m, cmds + ev, "bms60", tag="/guard_" + g, extra=x)
        for g, cmds, x in (("none", [], {}), ("wd", guard(46), {"wd_v": 46}), ("wd_both", guard(46, 38, 42), {"wd_v": 46})):
            wheel("supply_reverse", m, cmds + [(2.5, "REV")], v=36, tag="/guard_" + g, extra=dict(x, isink=0))

    # noise on the bus voltage measurement (1 count = 16 mV), three ways to decide a cut
    noises = {"n3": {"vbus_noise": 3}, "n20": {"vbus_noise": 20}, "n60": {"vbus_noise": 60},
              "spike5": {"vbus_noise": 3, "vbus_spike": 5, "vbus_spike_p": 0.01},
              "spike10": {"vbus_noise": 3, "vbus_spike": 10, "vbus_spike_p": 0.01}}
    for d, n in (("one", 1), ("two_loops", 2), ("reread", -2), ("reread3", -3)):
        for m in ("torque_15", "torque_30", "velocity_15", "velocity_30"):
            for k, x in noises.items():  # reversals into a connected battery: nothing to protect
                wheel("noise_reverse", m, [(0.9, "N%d" % n)] + guard(50) + [(1.5, "REV"), (2.5, "GO"), (3.5, "REV")], "bms60",
                      tag="/%s/%s" % (k, d), extra=x)
            for ms in (5, 5.2, 5.4, 7, 7.2, 7.4, 15, 15.2, 15.4):
                wheel("noise_lost", m, [(0.9, "N%d" % n)] + guard(50) + [(2.5, "REV"), (2.5 + ms / 1e3, "!battery_open=1")],
                      tsim=3, tag="/%gms/%s" % (ms, d), extra={"vbus_noise": 3})

    for m in ("torque_30", "velocity_30", "torque_15"):  # more margin: the watchdog of the ADC, 20 A, a larger capacitor
        for ms in (5, 5.2, 5.4, 7, 7.2, 7.4, 15, 15.2, 15.4):
            for t, x, c in (("wd", {"wd_v": 50}, 1e-3), ("2mF", {}, 2e-3), ("wd_2mF", {"wd_v": 50}, 2e-3)):
                wheel("noise_lost", m, [(0.9, "N-2")] + guard(50) + [(2.5, "REV"), (2.5 + ms / 1e3, "!battery_open=1")],
                      tsim=3, tag="/%gms/%s" % (ms, t), extra=dict(x, vbus_noise=3), cbus=c)
    for ms in (5, 5.2, 5.4, 7, 7.2, 7.4, 15, 15.2, 15.4):
        wheel("noise_lost", "torque_20", [(0.9, "N-2")] + guard(50) + [(2.5, "REV"), (2.5 + ms / 1e3, "!battery_open=1")],
              tsim=3, tag="/%gms/reread" % ms, extra={"vbus_noise": 3})

    # a voltage reading that blocks the loop (_readRegularADCVoltage() of the library) or not (0: by DMA), on two loops
    for lp in (505, 1000):
        for us in (0, 10, 20, 50, 100) if lp == 505 else (0, 20, 100):
            for d, n in (("one", 1), ("reread", -2)):
                x, tag = {"vbus_noise": 3, "vbus_read_us": us, "loop_us": lp}, "/loop%d/read%d/%s" % (lp, us, d)
                for m in ("torque_15", "torque_30"):
                    for k in range(20):  # the loss at 20 moments of the braking, so at any phase of the loop
                        ms = 5 + 0.27 * k
                        wheel("read_lost", m, [(0.9, "N%d" % n)] + guard(50) + [(2.5, "REV"), (2.5 + ms / 1e3, "!battery_open=1")],
                              tsim=2.6, tag="%s/%.2fms" % (tag, ms), extra=x)
                for m in ("torque_15", "velocity_15"):  # nothing to protect: is the motor still driven as well?
                    wheel("read_drive", m, [(0.9, "N%d" % n)] + guard(50) + [(2.5, "REV")], "bms60", tag=tag, extra=x)

    # a motor wire comes off, for good or for 0.3 s
    for m in ("torque_15", "torque_30", "velocity_15", "velocity_30", "voltage_20"):
        for p, first in (("none", []), ("guard", [(0.9, "N-2")] + guard(50)), ("phase", [(0.9, "N-2")] + guard(50) + [(1.04, "P5")])):
            for w in "ac":
                for back in (0, 0.3):
                    plug = lambda t: [(t, "!phase_open=" + w)] + ([(t + back, "!phase_open=none")] if back else [])
                    for name, ev in {"push": [(2, "!wall=1")] + plug(2.5), "brake": [(2.5, "REV")] + plug(2.51), "speed": plug(2.5),
                                     "start": [(1.5, "STOP")] + plug(3.4) + [(3.5, "GO")], "jam": [(2.0, "!load=500")] + plug(2.5)}.items():
                        wheel("phase_" + name, m, first + sorted(ev, key=lambda e: e[0]), "bms60", tsim=4.5, tag="/%s%s/%s" % (w, "/back" if back else "", p))

        for name, ev in {"start": [], "reverse": [(2.5, "REV")], "stop": [(2.5, "STOP")], "jam": [(2.5, "!load=500"), (3.5, "!load=0")], "wall": [(2.5, "!wall=1"), (3.5, "!wall=0")],
                         "air": [(0.8, "!grip=0"), (1.8, "!grip=%.3f" % GRIP["high"])], "low": [(1.5, "M0"), (2, "M4"), (3, "M-4")]}.items():  # all wires on: must not cut
            for t, x in (("", {}), ("/real", {"cs_off": 0.5, "cs_gain_err": 0.05, "cs_noise": 0.2})):
                wheel("phase_ok_" + name, m, [(0.3, "P5")] + ev, "bms60", tag=t, extra=x)

    # two phase currents measured, C = -A - B: each wire off in turn, with errors of the measurement (on A; noise on both).
    # f103: as measured on that board, rounded up; harsh: far worse
    errs = {"f103": {"cs_off": 0.1, "cs_gain_err": 0.03, "cs_noise": 0.1}, "harsh": {"cs_off": 1, "cs_gain_err": 0.10, "cs_noise": 0.3}}
    for m in ("torque_15", "torque_30", "velocity_15", "velocity_30"):
        for e, x in errs.items():
            for w in "abc":
                off, on = "!phase_open=" + w, "!phase_open=none"
                for name, ev in {"push": [(2, "!wall=1"), (2.5, off), (2.8, on)], "brake": [(2.5, "REV"), (2.51, off), (2.81, on)],
                                 "speed": [(2.5, off), (2.8, on)], "start": [(1.0, "ME0"), (1.0, "!wall=1"), (2.4, off), (2.5, "ME1"), (2.8, on)],
                                 "jam": [(2.0, "!load=500"), (2.5, off), (2.8, on)]}.items():
                    wheel("two_" + name, m, [(0.3, "P5")] + ev, "bms60", tsim=4, tag="/%s/%s" % (w, e), extra=x)
            for name, ev in {"start": [], "reverse": [(2.5, "REV")], "jam": [(2.5, "!load=500"), (3.5, "!load=0")], "wall": [(2.5, "!wall=1"), (3.5, "!wall=0")],
                             "low": [(1.5, "M0"), (2, "M4"), (3, "M-4")]}.items():
                wheel("two_ok_" + name, m, [(0.3, "P5")] + ev, "bms60", tag="/" + e, extra=x)

    # the whole fight: no protection, the bus guard, the guard and a restart that takes the speed of the wheel into account
    for m in modes:
        for b in ("nobms", "bms60"):
            for p, first, on in (("none", [], "ME1"), ("guard", [(0.9, "N-2")] + guard(50), "ME1"),
                                 ("guard_restart", [(0.9, "N-2")] + guard(50), "R"),
                                 ("all", [(0.9, "N-2")] + guard(50) + [(1.04, "P5")], "R")):
                ev = sorted(first + [(t, on if c == "RUN" else c) for _, _, l in FIGHT for t, c in l], key=lambda e: e[0])
                wheel("whole", m, ev, b, tsim=26, tag="/" + p)

    # RC battery of 6 cells (22.2 V, 8 Ah, no protection board) against the 10 cells: voltage at rest, resistance of the pack
    # with its wires and connectors (assumed: 0.02 new and warm, 0.06 cold or old). The cut is 7 to 8 V above a full battery
    packs = {"10s_full": (42, 0.15, 36, 50), "10s_low": (35, 0.15, 36, 50), "6s_full": (25.2, 0.02, 22.2, 32),
             "6s_full_old": (25.2, 0.06, 22.2, 32), "6s_low_old": (21, 0.06, 22.2, 32)}
    for pack, (v, r, nominal, cut) in packs.items():
        def six(ev):  # 60 rad/s is out of reach of 6 cells: same share of the top speed
            slow = lambda c: {"GO": "M36", "REV": "M-36"}.get(c, c) if pack[0] == "6" and m[0] == "v" else c
            return sorted([(0.0, "S%g" % nominal)] + [(t, slow(c)) for t, c in ev], key=lambda e: e[0])
        for m in ("torque_15", "torque_20", "torque_30", "velocity_15", "velocity_30"):
            for p, first, on in (("none", [], "ME1"), ("all", [(0.9, "N-2")] + guard(cut) + [(1.04, "P5")], "R")):
                go = [(0.11, "GO")]
                wheel("pack_whole", m, six(go + first + [(t, on if c == "RUN" else c) for _, _, l in FIGHT for t, c in l]), "nobms",
                      v=v, r=r, tsim=26, tag="/%s/%s" % (pack, p))
        if pack.endswith("full"):
            for m in ("torque_15", "torque_20", "torque_30"):
                for c in (0, cut, 50) if cut < 50 else (0, cut):
                    for k in range(20):
                        ms = 5 + 0.27 * k
                        wheel("pack_lost", m, six([(0.9, "N-2")] + (guard(c) if c else []) + [(2.5, "REV"), (2.5 + ms / 1e3, "!battery_open=1")]),
                              v=v, r=r, tsim=2.6, tag="/%s/cut%d/%.2fms" % (pack, c, ms))

    def weapon(name, sensor, mode, disc, events, bms="nobms", tsim=12, v=42, start="direct", real=False, ramp=1.5, tag="", extra={}, speed=900):
        kind, amps = mode.split("_")
        setup = ["MLC" + amps]
        run = ["MC0", "M" + amps] if kind == "torque" else ["MC1", "M%g" % speed]
        steps = [(0.0, c) for c in setup]
        if start == "openloop":  # ramp to 100 rad/s in 1.5 s, then closed loop
            steps += [(0.05 + ramp / 100 * k, "M%g" % k) for k in range(1, 101)]
            steps += [(ramp + 0.2, c) for c in run]
        else:
            steps += [(0.1, c) for c in run]
        more = {"R": 0.042, "cs_off": 0.3, "cs_gain_err": 0.03, "cs_noise": 0.15} if real else {}  # assumed: hot copper, real amplifier
        more.update(extra)
        out["weapon/%s/%s/%s/%s/%s%s" % (name, sensor + ("" if start == "direct" else "_ol"), mode, disc, bms, ("/real" if real else "") + tag)] = {
            "sketch": "weapon_" + sensor, "motors": 1, "tsim": tsim, "steps": steps + events,
            "event": next((t for t, c in events if c[0] not in "VTZN"), 0),
            "model": {**WEAPON, "J": J_ROTOR + DISCS[disc], **battery(bms, v, 1), **more}}

    for sensor, start in (("hall", "direct"), ("observer", "direct"), ("observer", "openloop")):
        for mode in ("torque_20", "torque_40", "velocity_20", "velocity_40"):
            for disc, j in DISCS.items():
                j += J_ROTOR
                weapon("start", sensor, mode, disc, [], "nobms", start=start)
                if disc == "1kJ":  # the lightest and the heaviest only
                    continue
                hit = lambda part: "!load=%.0f" % (j * part * 900 / 1e-3)  # speed lost in 1 ms, from 900 rad/s
                weapon("hit_half", sensor, mode, disc, [(9, hit(0.5)), (9.001, "!load=0")], start=start, tsim=16)
                weapon("hit_stop", sensor, mode, disc, [(9, "!load=1e5"), (9.02, "!load=0")], start=start, tsim=16)
                for f in ([], [(9, hit(0.5)), (9.001, "!load=0")], [(9, "!load=1e5"), (9.02, "!load=0")]):
                    weapon(["start", "hit_half", "hit_stop"][0 if not f else 1 if f[1][0] < 9.01 else 2], sensor, mode, disc, f,
                           start=start, tsim=16, real=True)
                weapon("jam", sensor, mode, disc, [(9, "!load=1e5")], start=start, tsim=12)
            for b in ("bms30", "bms60"):
                weapon("start", sensor, mode, "2kJ", [], b, start=start)
            if mode[:3] == "vel":
                for b in ("nobms", "bms60"):
                    weapon("brake", sensor, mode, "2kJ", [(9, "M0")], b, start=start)
                weapon("brake_unplug", sensor, mode, "2kJ", [(9, "!battery_open=1"), (9.001, "M0")], start=start)
                weapon("brake", sensor, mode, "2kJ", [(9, "M0")], "bms60", start=start, v=37, tag="/37V")
            if start == "openloop":  # slower ramps, one imperfection at a time
                for r in (3, 6):
                    weapon("start", sensor, mode, "2kJ", [], start=start, real=True, ramp=r, tag="/ramp%gs" % r, tsim=15)
                j = DISCS["2kJ"] + J_ROTOR
                for name, f in {"hit_half": [(14, "!load=%.0f" % (j * 450 / 1e-3)), (14.001, "!load=0")],
                                "hit_stop": [(14, "!load=1e5"), (14.02, "!load=0")]}.items():
                    weapon(name, sensor, mode, "2kJ", f, start=start, real=True, ramp=6, tag="/ramp6s", tsim=24)
            if sensor == "observer":
                for k, x in {"hot": {"R": 0.042}, "offset": {"cs_off": 0.3}, "gain": {"cs_gain_err": 0.03}, "noise": {"cs_noise": 0.15}}.items():
                    weapon("start", sensor, mode, "2kJ", [], start=start, tag="/" + k, extra=x)
            weapon("disable", sensor, mode, "2kJ", [(9, "ME0")], start=start)

    # a Phoque2 board: 36 V at most, MOSFETs of 45 V, a switch for a brake resistor that a comparator closes. 8 cells:
    # 33.6 V full. cbus: the bench value, and a small one (assumed)
    phoque = {"vbr": 45, "rds": 0.002, "vbrake": 35, "vbrake_hyst": 0.5}
    lost = [(9, "!battery_open=1"), (9.001, "M0")]
    for mode in ("velocity_20", "velocity_40"):
        for c in (1.41e-3, 0.4e-3):
            t = "/phoque/%.1fmF" % (c * 1e3)
            for r in (0, 0.5, 0.8, 1, 1.2, 1.5, 2, 3):
                e = dict(phoque, cbus=c, rbrake=r)
                weapon("brake_unplug", "hall", mode, "2kJ", lost, v=33.6, tag=t + "/brake%g" % r, extra=e)
                if r in (0, 1, 2):
                    weapon("brake", "hall", mode, "2kJ", [(9, "M0")], v=33.6, tag=t + "/brake%g" % r, extra=e)
                    # 24 V lab supply: it takes nothing back
                    weapon("brake_supply", "hall", mode, "2kJ", [(9, "M0")], v=24, speed=600, tag=t + "/brake%g" % r,
                           extra=dict(e, isink=0, vbrake=27))
            for ms in (0.25, 0.5, 1, 2):
                weapon("brake_unplug", "hall", mode, "2kJ", lost + [(9.001 + ms * 1e-3, "ME0")], v=33.6,
                       tag=t + "/off%gms" % ms, extra=dict(phoque, cbus=c))
    for mode in ("velocity_20", "velocity_40"):
        for c in (1.41e-3, 0.4e-3):
            for g, cmds, x in (("none", [], {}), ("cut", guard(38), {}), ("both", guard(38, 34.5, 36.5), {}),
                               ("wd", guard(38), {"wd_v": 38}), ("wd_both", guard(38, 34.5, 36.5), {"wd_v": 38})):
                e = dict(phoque, cbus=c, **x)
                t = "/phoque/%.1fmF/guard_%s" % (c * 1e3, g)
                weapon("lost_braking", "hall", mode, "2kJ", cmds + [(9, "M0"), (9.05, "!battery_open=1")], v=33.6, tag=t, extra=e)
                weapon("brake", "hall", mode, "2kJ", cmds + [(9, "M0")], v=33.6, tag=t, extra=e)
                weapon("hit_stop", "hall", mode, "2kJ", cmds + [(9, "!load=1e5"), (9.02, "!load=0")], v=33.6, tag=t, extra=e)
    return out
