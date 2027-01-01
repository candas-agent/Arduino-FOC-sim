"""Unit tests of suite/measures.py on signals whose answer is known, of the stop rule of suite/phased.py and of
suite/split.py."""
import math
import json
import math
import os
import subprocess
import sys
import tempfile
import unittest

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "suite"))
import build  # noqa: E402
import idle  # noqa: E402
import measures  # noqa: E402
import phased  # noqa: E402
import run_suite as rs  # noqa: E402
import share  # noqa: E402
import split  # noqa: E402
import spread  # noqa: E402
import unchanged  # noqa: E402

DT = 1e-3


def sampled(f, t0, t1):
    t = [t0 + k * DT for k in range(int(round((t1 - t0) / DT)))]
    return t, [f(x) for x in t]


class Measures(unittest.TestCase):
    def test_second_order_step(self):
        """Underdamped step 0 -> 2 at t = 1: overshoot exp(-pi z / sqrt(1 - z^2)), settles to the target."""
        z, wn = 0.3, 30.0
        wd = wn * math.sqrt(1 - z * z)

        def f(t):
            if t < 1:
                return 0.0
            u = t - 1
            return 2 * (1 - math.exp(-z * wn * u) * (math.cos(wd * u) + z / math.sqrt(1 - z * z) * math.sin(wd * u)))
        t, x = sampled(f, 0, 3)
        m = measures.phase_measures(t, x, 1, 3, 2.0, 0.0, 0.05, 0.0, 0.2)
        expected = 100 * math.exp(-math.pi * z / math.sqrt(1 - z * z))
        self.assertTrue(m["settled"])
        self.assertAlmostEqual(m["overshoot_pct"], expected, delta=0.5)
        self.assertLess(abs(m["mean_error"]), 1e-3)
        # 5 % band of a 2nd order system: the envelope exp(-z wn t) < 0.05 sqrt(1 - z^2) bounds the settling time
        bound = -math.log(0.05 * math.sqrt(1 - z * z)) / (z * wn)
        self.assertLess(m["settling_time"], bound + DT)
        self.assertGreater(m["settling_time"], 0.5 * bound)

    def test_first_order_settling(self):
        """1 - exp(-t / tau) enters a 5 % band at tau ln 20, no overshoot."""
        tau = 0.1
        t, x = sampled(lambda u: 1 - math.exp(-u / tau), 0, 2)
        m = measures.phase_measures(t, x, 0, 2, 1.0, 0.0, 0.05, 0.0, 0.3)
        self.assertAlmostEqual(m["settling_time"], tau * math.log(20), delta=2 * DT)
        self.assertEqual(m["overshoot_pct"], 0.0)

    def test_sine_ripple(self):
        """5 + 0.2 sin(2 pi 50 t): peak to peak 0.4, rms 0.2 / sqrt 2, no mean error."""
        t, x = sampled(lambda u: 5 + 0.2 * math.sin(2 * math.pi * 50 * u), 0, 2)
        m = measures.phase_measures(t, x, 0, 2, 5.0, None, 0.05, 0.0, 0.3)
        self.assertAlmostEqual(m["ripple_pp"], 0.4, delta=0.005)
        self.assertAlmostEqual(m["ripple_rms"], 0.2 / math.sqrt(2), delta=0.002)
        self.assertLess(abs(m["mean_error"]), 0.002)

    def test_short_stop_after_settling(self):
        """The motor stops for 0.1 s, 0.6 s after it settled, 1 % too fast before: ripple, not a longer rise."""
        t = [k * 0.001 for k in range(3000)]
        x = [0.0 if ti < 1 else 0.0 if 1.6 <= ti < 1.7 else 5.05 if ti < 1.7 else 5.0 for ti in t]
        m = measures.phase_measures(t, x, 1.0, 3.0, 5.0, 0.0, 0.05, 0.3, 0.3)
        self.assertAlmostEqual(m["ripple_pp"], 5.05)

    def test_never_settles(self):
        """An oscillation wider than the band never settles."""
        t, x = sampled(lambda u: 1 + 0.5 * math.sin(2 * math.pi * 3 * u), 0, 2)
        m = measures.phase_measures(t, x, 0, 2, 1.0, 0.0, 0.05, 0.0, 0.3)
        self.assertFalse(m["settled"])

    def test_free_target(self):
        """Free target: settles on its own final value; the mean is that value."""
        t, x = sampled(lambda u: 7 * (1 - math.exp(-u / 0.2)), 0, 3)
        m = measures.phase_measures(t, x, 0, 3, None, None, 0.02, 0.0, 0.3)
        self.assertTrue(m["settled"])
        self.assertAlmostEqual(m["mean"], 7.0, delta=0.05)
        self.assertNotIn("mean_error", m)

    def test_ramp_settle_from(self):
        """A ramp to 10 ending at t = 1: settling counted from the end of the ramp."""
        t, x = sampled(lambda u: min(10.0, 10 * u), 0, 2)
        m = measures.phase_measures(t, x, 0, 2, 10.0, 0.0, 0.01, 0.0, 0.3, settle_from=1.0)
        self.assertAlmostEqual(m["settling_time"], 0.0, delta=2 * DT)


class StoppingPhase(unittest.TestCase):
    """Phased suite: which failure stops a run."""
    LIST = ["prologue", "1 tune", "2 torque", "3 velocity", "4 angle", "6 limits"]

    def stop(self, failed, was=None, sensor="hall", status="fail"):
        def phases(names):
            return {p: "fail" if p in names else "pass" for p in self.LIST}
        s = {"phase_list": self.LIST, "combo": {"sensor": sensor}}
        return phased.stopping_phase(s, phases(failed), status, None if was is None else phases(was))

    def test_new_failure_stops(self):
        for p in self.LIST[:4]:
            self.assertEqual(self.stop([p, "6 limits"], was=[]), p)
            self.assertEqual(self.stop([p, "6 limits"]), p)

    def test_setup_timeout_is_a_startup_failure(self):
        c = {"name": "monitor setup_timeout", "ok": False, "detail": "first at 30.000 s, 1 times"}
        s = {"phase_list": self.LIST, "marks": {"prologue": 0, "6 limits": 20}}
        self.assertEqual(phased.tag_phases(s, [c])[0]["phase"], "prologue")

    def test_names_shown(self):
        self.assertEqual(phased.shown("| a-b~from5 | pass | 3 velocity | prologue |"), "| a-b from angle | pass | velocity | init |")
        self.assertEqual(phased.shown("- [3 velocity] p7 P3 v 2 speed: value 3"), "- [velocity] v 2 speed: value 3")
        self.assertEqual(phased.shown("- [4 angle] p2 P4 move -1.8 angle ripple"), "- [angle] move -1.8 angle ripple")
        self.assertEqual(phased.shown("- [4 angle] p1 P4 move 3 angle ripple"), "- [angle] move 3 angle ripple")

    def test_init_steps(self):
        combo = {"sensor": "encoder", "driver": "3pwm_cs", "torque": "foc_current", "motor": "gimbal"}

        def split(serial, checks, start_phase=0, **kw):
            checks = [dict(ok=False, phase="prologue", **c) for c in checks]
            s = {"combo": dict(combo, **kw), "start_phase": start_phase}
            r = phased.split_init(s, {"prologue": "fail"}, checks, serial)
            return " ".join("%s:%s" % (n, x) for n, x in r.items())
        stuck = [{"name": "monitor setup_timeout"}, {"name": "run"}, {"name": "align setup zero", "detail": "not here"}]
        a, b, c = "MOT:Align sensor.\nMOT:Index search...\n", "MOT:sensor dir: CW\n", "MOT:Align current sense.\n"
        end = "\n[sim] setup() returned at 1 s"
        self.assertEqual(split(a, stuck), "index:fail dir:None zero:None current:None")
        self.assertEqual(split(a + b, stuck), "index:pass dir:pass zero:fail current:None")
        self.assertEqual(split(a + b + c, stuck), "index:pass dir:pass zero:pass current:fail")
        self.assertEqual(split("MOT:Align sensor.\n", stuck, sensor="hall"), "dir:fail zero:None current:None")
        err = [{"name": "serial", "detail": "sketch printed 'MOT:Align error!'"}]
        self.assertEqual(split(a + b + c + "MOT:Align error!" + end, err), "index:pass dir:pass zero:pass current:fail")
        pp = [{"name": "serial", "detail": "sketch printed 'MOT:PP check: fail - est. pp: 9'"}]
        self.assertEqual(split(a + b + "MOT:PP check: fail - est. pp: 9\n" + c + end, pp),
                         "index:pass dir:fail zero:None current:None")
        wrong = [{"name": "align setup zero"}]
        self.assertEqual(split(a + b + c + end, wrong), "index:pass dir:pass zero:fail current:None")
        self.assertEqual(split(c + end, [{"name": "p0 prologue loop closed speed"}], sensor="observer"),
                         "current:pass spin-up:fail")
        # continuation: stored alignment; unknown step or no step at all: still a failure
        self.assertEqual(split(a, stuck, start_phase=2), "index:fail current:None")
        self.assertEqual(split("", stuck), "init:fail index:None dir:None zero:None current:None")
        self.assertEqual(split("", stuck, sensor="openloop", driver="3pwm"), "init:fail")

    def test_step_names(self):
        labels = ["P1 iq step", "P1 iq 0", "P2 foc_current 1", "P2 foc_current -1", "P2 foc_current 0", "P3 v 5 (mean)",
                  "P3 v -10 (mean)", "P3 v 2 (mean)", "P3 v 0 (mean)", "P4 hold", "P4 move 3", "P4 move -3"]
        s = {"combo": {"sensor": "hall"}, "phases": [{"label": x} for x in labels]}

        def steps(phase, *names):
            checks = [{"name": n.strip("!"), "ok": n[0] != "!", "phase": phase} for n in names]
            return " ".join("%s:%s" % (n, x) for n, x in phased.phase_steps(s, checks, phase).items())
        self.assertEqual(steps("1 tune", "p0 P1 iq step iq mean", "p1 P1 iq 0 iq ripple_pp", "1 tune gain q P",
                               "1 tune iq at rest 0.2"), "gains:pass step:pass stop:pass")
        self.assertEqual(steps("2 torque", "p2 P2 foc_current 1 iq mean", "!2 torque iq at rest 1", "p3 P2 foc_current -1 iq",
                               "p4 P2 foc_current 0 iq ripple_pp"), "+:fail -:pass 0:pass")
        self.assertEqual(steps("3 velocity", "3 velocity mean speed 5", "3 velocity mean speed -10",
                               "!3 velocity mean speed 2", "3 velocity mean speed 0"),
                         "step:pass reverse:pass slow:fail stop:pass")
        s["combo"]["sensor"] = "openloop"
        s["phases"] = [{"label": "P3 v %s open loop" % v} for v in (1, -1, 0)]
        self.assertEqual(steps("3 velocity", "3 velocity mean speed 0", "!3 velocity mean speed -1", "3 velocity mean speed 1"),
                         "step:pass reverse:fail stop:pass")
        s["phases"] = [{"label": x} for x in labels]
        self.assertEqual(steps("4 angle", "p11 P4 move -3 angle delta_error", "p10 P4 move 3 angle ripple_pp",
                               "!p9 P4 hold angle ripple_pp", "!monitor overcurrent"),
                         "hold:fail move:pass back:pass overcurrent:fail")
        s["phases"].append({"label": "P4 below zero -7.3"})
        self.assertEqual(steps("4 angle", "!p12 P4 below zero -7.3 angle delta_error", "p11 P4 move -3 angle delta_error"),
                         "back:pass negative:fail")
        self.assertEqual(steps("6 limits", "6 limits true current", "6 limits mean speed 3"),
                         "current:pass speed:pass")

    def test_table(self):
        rows = [(["a", "pass"], [("✅", {}), ("✅", {"stop": "✅", "step": "✅"}), ("✅", {"current": "✅"})]),
                (["b", "fail"], [("✅", {}), ("❌", {"stop": "✅→❌", "step": "✅", "overcurrent": "❌"}), None]),
                (["c", "fail"], [("✅→❌", {}), ("➖", {}), ("➖", {})])]
        L = phased.table(["build", "velocity", "limits"], rows)
        self.assertEqual(L[1].count("<th"), 5)
        self.assertIn('<th colspan="3">', L[1])
        self.assertEqual([x.split(">")[1] for x in L[2].split("<th")[1:]], ["step", "stop", "overcurrent"])
        self.assertEqual(L[3], "<tr><td>a<td>pass<td>✅<td>✅<td>✅<td><td>✅")
        self.assertEqual(L[4], "<tr><td>b<td>fail<td>✅<td>✅<td>✅→❌<td>❌<td>")
        self.assertEqual(L[5], '<tr><td>c<td>fail<td>✅→❌<td colspan="3" align="center">➖<td>➖')

    def test_column_help_in_doc(self):
        with open(os.path.join(os.path.dirname(phased.__file__), "..", "docs", "phased.md")) as f:
            doc = f.read()
        for c in list(phased.INIT_GROUPS) + [p.split()[-1] for p in phased.PHASES[1:]]:
            self.assertIn('<a name="%s"></a>' % c, doc)
            self.assertNotIn('"', phased.COLUMN_HELP[c][0])

    def test_tally(self):
        self.assertEqual(phased.tally(["pass"] * 3), "all 3 passed")
        self.assertEqual(phased.tally(["pass", "fail", "known bug", "fail"]), "2 failed, 1 known bug / 4")

    def test_worst(self):
        self.assertEqual(phased.worst(["pass", "fail", None]), "fail")
        self.assertEqual(phased.worst(["pass", None]), None)
        self.assertEqual(phased.worst(["pass", "pass"]), "pass")

    def test_new_failures(self):
        per, was = {"3 velocity": "fail", "4 angle": "fail"}, {"3 velocity": "fail", "4 angle": "pass"}
        self.assertEqual(phased.new_failures(per, was), ["4 angle"])
        self.assertEqual(phased.new_failures(per, None), [])

    def test_position_stops_in_open_loop_only(self):
        self.assertIsNone(self.stop(["4 angle"], was=[]))
        self.assertEqual(self.stop(["4 angle"], was=[], sensor="openloop"), "4 angle")

    def test_failure_known_on_dev_does_not_stop(self):
        self.assertIsNone(self.stop(["3 velocity", "6 limits"], was=["3 velocity"]))
        self.assertEqual(self.stop(["3 velocity", "4 angle"], was=["3 velocity"], sensor="openloop"), "4 angle")
        self.assertIsNone(self.stop(["3 velocity"], status="known bug"))


class KnownChecks(unittest.TestCase):
    """A known bug of some checks of one phase, that the reference (made on a PC) does not have."""
    BUG = {"match": "phased/*-openloop-*", "phase": "4 angle", "check": "*below zero*", "about": "sine"}
    WAS = {"3 velocity": "pass", "4 angle": "pass"}

    def known(self, *names, phase="4 angle"):
        s = {"id": "phased/hub-openloop-3pwm", "phase_list": list(self.WAS), "known_bugs": [self.BUG]}
        return phased.known_checks(s, [{"phase": phase, "name": n} for n in names], self.WAS, self.WAS)

    def test_only_these_checks(self):
        bug, was, dev = self.known("p7 P4 below zero -7.3 angle delta_error")
        self.assertEqual((bug, was["4 angle"], dev["4 angle"], was["3 velocity"]), (self.BUG, "fail", "fail", "pass"))

    def test_another_check_of_the_phase_is_new(self):
        bug, was, _ = self.known("p7 P4 below zero -7.3 angle delta_error", "p5 P4 move 3 angle delta_error")
        self.assertEqual((bug, was["4 angle"]), (None, "pass"))

    def test_fixed(self):  # nothing fails: the phase failed on this processor before
        self.assertEqual(self.known()[1]["4 angle"], "fail")

    def test_processor(self):
        self.assertEqual({k["processor"] for k in phased.load("phased.yaml")["known_bugs"] if "check" in k}, {"arm"})


class KnownChecksOfAnExample(unittest.TestCase):
    """known_bugs of tests/scenarios.yaml: some checks only, in a scenario that passes in the reference (run_suite.judge)."""

    @staticmethod
    def judge(*failed):
        s = {"limits": {}, "reference": {}, "known_checks": [{"check": "p3 *", "about": "sine"}]}
        return rs.judge(s, {"health": [{"name": n, "ok": False} for n in failed], "measures": {}}, {"_status": "pass"})

    def test_known(self):
        self.assertEqual(self.judge("p3 -3.1416 angle")["status"], "known bug")

    def test_another_check_is_a_failure(self):
        self.assertEqual(self.judge("p3 -3.1416 angle", "p1 6.2832 angle")["status"], "fail")

    def test_fixed(self):
        v = self.judge()
        self.assertEqual((v["status"], v["note"]), ("pass", "known bug not reproduced: fixed?"))


class FailedReference(unittest.TestCase):
    """The numbers of a reference run that failed are not a reference: a motor that did not turn has no ripple."""

    @staticmethod
    def judge(status, *failed, ripple=0.3):
        s = {"limits": {"settling_time": 1.5}, "reference": {"rel": 0.1, "abs": {}}, "known_bug": "x"}
        ph = {"quantity": "speed", "values": {"ripple_pp": ripple}}
        return rs.judge(s, {"health": [{"name": n, "ok": False} for n in failed], "measures": {"p1 T5 speed": ph}},
                        {"_status": status, "p1 T5 speed": {"ripple_pp": 0.0}})

    def test_fixed(self):
        self.assertEqual(self.judge("known bug")["status"], "pass")

    def test_still_there(self):
        self.assertEqual(self.judge("known bug", "exit")["status"], "known bug")

    def test_another_failure_is_not_the_known_bug(self):
        def verdict(was, *bad, **more):
            a = {"health": [{"name": n, "ok": False} for n in bad], "measures": {}}
            return rs.judge(dict({"limits": {}, "reference": {"rel": 0.1, "abs": {}}}, **more), a,
                            {"_status": "fail", "_failed": was})
        self.assertEqual(verdict(["p1"], "p1")["status"], "dev fails too")
        self.assertEqual(verdict(["p1"], "p1", known_bug="x")["status"], "known bug")
        for more in ({}, {"known_bug": "x"}):
            got = verdict(["p1"], "p1", "p2", **more)
            self.assertEqual((got["status"], [c["name"] for c in got["checks"] if c.get("new")]), ("fail", ["p2"]))
            self.assertEqual(rs.to_confirm(got["checks"], {}), {})
        self.assertEqual(verdict(["run"], "p2")["status"], "dev fails too")  # dev stopped before: nothing is known

    def test_crash_is_not_the_known_bug(self):
        self.assertEqual(self.judge("known bug", "run")["status"], "fail")

    def test_good_reference_counts(self):
        self.assertEqual(self.judge("pass")["status"], "known bug")


class Idle(unittest.TestCase):
    """Tests that test nothing (suite/idle.py): each kind is found, and what tests/idle.yaml allows is not reported."""

    def found(self, **runs):
        with tempfile.TemporaryDirectory() as tmp:
            for name, (speeds, commands, unread) in runs.items():
                os.mkdir(os.path.join(tmp, name))
                for file, text in (("trace.csv", "t,w\n" + "".join("%d,%g\n" % x for x in enumerate(speeds))),
                                   ("scenario.cfg", "mon_i_t=1\n" + commands), ("unread.txt", unread)):
                    with open(os.path.join(tmp, name, file), "w") as f:
                        f.write(text)
            os.mkdir(os.path.join(tmp, "crashed"))
            return idle.find({name: os.path.join(tmp, name) for name in list(runs) + ["crashed"]})

    def test_never_turns(self):
        self.assertEqual(self.found(a=([0, 0.01], "@1.0 M5\n", "")), [("never turns", "a", "")])
        self.assertEqual(self.found(a=([0, 0.01], "@1.0 M0\n@2.0 MC1\n", "")), [])  # nothing is asked for
        self.assertEqual(self.found(a=([0, 3], "@1.0 M5\n", "")), [])

    def test_same_run(self):
        self.assertEqual(self.found(a=([0, 3], "", ""), b=([0, 3], "", ""), c=([0, 4], "", "")), [("same as", "b", "a")])

    def test_setting_never_read(self):
        self.assertEqual(self.found(a=([0, 3], "", "cs_nois\nmon_i_t\n")), [("never read", "a", "cs_nois")])

    def test_meant(self):
        allowed = [{"kind": "same as", "match": "b*", "detail": "a"}, {"kind": "never turns", "match": "z"}]
        new, unused = idle.judge([("same as", "b1", "a"), ("same as", "b1", "c")], allowed)
        self.assertEqual((new, unused), ([("same as", "b1", "c")], allowed[1:]))


class BusVoltage(unittest.TestCase):
    """Braking on a supply that takes nothing back: the voltage limit is a known bug of dev, a higher peak is a failure."""

    @staticmethod
    def judge(bus_max, *failed):
        s = {"limits": {"settling_time": 1.5}, "reference": {"rel": 0.1, "abs": {}},
             "known_checks": [{"check": "monitor bus_voltage_high", "about": "x"}]}
        ph = {"quantity": "speed", "values": {"bus_max": bus_max}}
        return rs.judge(s, {"health": [{"name": n, "ok": False} for n in failed], "measures": {"p2 M0 speed": ph}},
                        {"_status": "known bug", "p2 M0 speed": {"bus_max": 67.4}})["status"]

    def test_as_dev(self):
        self.assertEqual(self.judge(67.4, "monitor bus_voltage_high"), "known bug")

    def test_higher(self):
        self.assertEqual(self.judge(80.0, "monitor bus_voltage_high"), "fail")

    def test_other_failure(self):
        self.assertEqual(self.judge(67.4, "monitor bus_voltage_high", "monitor overcurrent"), "fail")

    def test_fixed(self):
        self.assertEqual(self.judge(50.0), "pass")


class SmallMove(unittest.TestCase):
    """limits: delta_error_part of tests/scenarios.yaml: a small move that is not made is a failure."""

    @staticmethod
    def judge(delta, error):
        s = {"limits": {"settling_time": 1, "overshoot_pct": 1, "delta_error": 0.15, "delta_error_part": 0.5}, "reference": {}}
        ph = {"quantity": "angle", "delta": delta, "values": {"delta_error": error}}
        return rs.judge(s, {"health": [], "measures": {"p1 T angle": ph}}, None)["status"]

    def test_not_made(self):
        self.assertEqual((self.judge(-0.1, 0.1), self.judge(0.1, 0.01)), ("fail", "pass"))

    def test_large_move(self):
        self.assertEqual((self.judge(3.14, 0.14), self.judge(3.14, 0.16)), ("pass", "fail"))


class RiseEnd(unittest.TestCase):
    """The end of the rise is not ripple, whichever side of the settling band a sample falls."""

    def ripple(self, first):
        t = [k * 1e-3 for k in range(1000)]
        x = [0.0, first] + [0.2] * 998
        return measures.phase_measures(t, x, 0, 1, 0.2, 0.0, 0.0, 0.03, 0.2)

    def test_first_sample(self):
        self.assertEqual((self.ripple(0.1698)["ripple_pp"], self.ripple(0.1707)["ripple_pp"]), (0, 0))
        self.assertEqual((self.ripple(0.1698)["settling_time"], self.ripple(0.1707)["settling_time"]), (0.002, 0.001))

    def test_end_of_the_rise(self):
        t = [k * 1e-3 for k in range(1000)]
        slow = [0.2 * (1 - math.exp(-ti / 0.05)) + 0.001 * math.sin(300 * ti) for ti in t]
        start = measures.phase_measures(t, slow, 0, 1, 0.2, 0.0, 0.0, 0.03, 0.2)
        self.assertAlmostEqual(start["settling_time"], 0.095, delta=0.003)
        self.assertGreater(start["steady_from"], 0.2)   # the rise is over when what is left of it is less than the ripple
        self.assertLess(start["ripple_pp"], 0.004)      # 0.002 of ripple, 0.03 more from the settling on
        self.assertEqual(measures.rise_end(t, [0.2] * 1000, 0.1, 1, 0.2), 0.1)   # already there

    def test_crossing_the_final_value_is_not_the_end(self):
        """A swing that dies out crosses its final value several times: the same curve gave another ripple depending on
        whether one sample fell on that value."""
        t = [k * 1e-3 for k in range(1000)]
        def ripple(on_it):
            x = [0.2 + 0.02 * math.exp(-ti / 0.05) * math.cos(100 * ti) if ti < 0.3 else 0.2 for ti in t]
            if on_it:
                x[47] = 0.2
            return measures.phase_measures(t, x, 0, 1, 0.2, 0.0, 0.0, 0.03, 0.2)["ripple_pp"]
        self.assertEqual((ripple(False), ripple(True)), (0, 0))

    def test_later_ripple_counts(self):
        t = [k * 1e-3 for k in range(1000)]
        x = [0.0] * 5 + [0.2] * 495 + [0.21] + [0.2] * 499
        self.assertAlmostEqual(measures.phase_measures(t, x, 0, 1, 0.2, 0.0, 0.0, 0.03, 0.2)["ripple_pp"], 0.01)


class CurrentStep(unittest.TestCase):
    """The current rises in a few ms: rise and settling time from its finer record (fine.csv)."""

    TAU = 0.5e-3

    def fine(self, target=1.0, before=0.0):
        t = [k * rs.FINE["fine_dt"] for k in range(int(rs.FINE["fine_t"] / rs.FINE["fine_dt"]))]
        return {"t": t, "iq": [target + (before - target) * math.exp(-u / self.TAU) for u in t]}

    def test_first_order(self):
        p = {"t": 0.0, "target": 1.0}
        got = rs.current_step({"settling_time": 0.002, "band": 0.05}, self.fine(), p, 1.0)
        self.assertAlmostEqual(got["rise_time"], self.TAU * math.log(9), delta=4e-5)
        self.assertAlmostEqual(got["settling_time"], self.TAU * math.log(20), delta=4e-5)
        down = rs.current_step({"settling_time": 0.002, "band": 0.02}, self.fine(0.0, 1.0), dict(p, target=0.0), 1.0)
        self.assertAlmostEqual(down["rise_time"], self.TAU * math.log(9), delta=4e-5)

    def test_nothing_to_time(self):
        p = {"t": 0.0, "target": 1.0}
        self.assertNotIn("rise_time", rs.current_step({"settling_time": 0.0, "band": 0.05}, self.fine(1.0, 1.0), p, 1.0))
        slow = rs.current_step({"settling_time": 0.4, "band": 0.05}, self.fine(), p, 1.0)
        self.assertNotIn("settling_time", slow)  # settles after the end of the record: from the trace
        self.assertEqual(rs.current_step({"settling_time": 0.0, "band": 0.05}, self.fine(), dict(p, target=None), 1.0), {})

    def test_margin_from_dev(self):
        """The margin of a current step is what dev itself covers, or a small resolution."""
        s = {"limits": {"overshoot_pct": 150, "settling_time": 1.5}, "loop_us": 100,
             "reference": rs.load_yaml("scenarios.yaml")["defaults"]["reference"]}
        key = "p0 T1 iq"

        def status(value, rng=None):
            ref = {"_status": "pass", key: {"settling_time": 0.002}}
            if rng:
                ref["_range"] = {key: {"settling_time": rng}}
            return rs.judge(s, {"health": [], "measures": {key: {"quantity": "iq", "values": {"settling_time": value}}}}, ref)["status"]
        self.assertEqual([status(0.0023), status(0.005)], ["pass", "fail"])  # 10 % and two loops of 100 us
        self.assertEqual([status(0.005, [0.002, 0.004]), status(0.0065, [0.002, 0.004])], ["pass", "fail"])

    def test_margin_at_zero_current(self):
        """A few mA more at a target of 0 are not a failure, at another target they are."""
        s = {"limits": {"overshoot_pct": 150, "settling_time": 1.5}, "loop_us": 100,
             "reference": rs.load_yaml("scenarios.yaml")["defaults"]["reference"]}
        key = "p1 P1 iq 0 iq"

        def status(target, value):
            ref = {"_status": "pass", key: {"ripple_pp": 0.004}}
            return rs.judge(s, {"health": [], "measures": {key: {"quantity": "iq", "target": target, "values": {"ripple_pp": value}}}}, ref)["status"]
        self.assertEqual([status(0.0, 0.009), status(1.0, 0.009), status(0.0, 0.012)], ["pass", "fail", "fail"])

    def test_margin_of_a_settling_time(self):
        """Speed: 10 % and two samples of the trace, or 10 % and what dev covers."""
        s = {"limits": {"overshoot_pct": 150, "settling_time": 1.5}, "loop_us": 100, "rec_dt": 0.001,
             "reference": rs.load_yaml("scenarios.yaml")["defaults"]["reference"]}
        key = "p0 T1 speed"

        def status(value, rng=None):
            ref = {"_status": "pass", key: {"settling_time": 0.1}}
            if rng:
                ref["_range"] = {key: {"settling_time": rng}}
            return rs.judge(s, {"health": [], "measures": {key: {"quantity": "speed", "values": {"settling_time": value}}}}, ref)["status"]
        self.assertEqual([status(0.1115), status(0.12)], ["pass", "fail"])
        self.assertEqual([status(0.2, [0.1, 0.15]), status(0.22, [0.1, 0.15])], ["pass", "fail"])


class Spread(unittest.TestCase):
    """What dev covers by itself with other inertias (suite/spread.py), and how a run is compared with it."""
    S = {"limits": {}, "reference": {"rel": 0.1, "abs": {"speed": 0.0}}}

    @staticmethod
    def run_(ripple, mean=5.0, phases=None, **more):
        return dict({"p1 P3 v 5 speed": {"ripple_pp": ripple, "mean": mean}}, _status="pass",
                    _phases=phases or {"3 velocity": "pass"}, **more)

    def reference(self, *ripples):
        return spread.add_spread({"a": self.run_(ripples[0])}, [{"a": self.run_(x)} for x in ripples[1:]])["a"]

    def judge(self, ref, ripple, mean=5.0):
        a = {"health": [], "measures": {"p1 P3 v 5 speed": {"quantity": "speed", "values": {"ripple_pp": ripple, "mean": mean}}}}
        return rs.judge(self.S, a, ref)["status"]

    def test_range(self):
        ref = self.reference(1.0, 1.5, 0.8)
        self.assertEqual(ref["_range"], {"p1 P3 v 5 speed": {"ripple_pp": [0.8, 1.5]}})
        self.assertEqual(self.judge(ref, 1.6), "pass")
        self.assertEqual(self.judge(ref, 1.7), "fail")   # 10 % above what dev covers
        self.assertEqual(self.judge(self.reference(1.0, 1.0), 1.6), "fail")
        self.assertEqual(self.judge(ref, 1.0, mean=4.0), "fail")

    def test_unstable_and_optional(self):
        ref = spread.add_spread({"a": self.run_(1.0)}, [{"a": {"_status": "fail", "_phases": {"3 velocity": "fail"}}}])["a"]
        self.assertEqual((ref["_unstable"], ref["_optional"]), ({"3 velocity": 1}, ["p1 P3 v 5 speed"]))
        self.assertEqual(rs.judge(self.S, {"health": [], "measures": {}}, ref)["status"], "pass")
        self.assertEqual(rs.judge(self.S, {"health": [], "measures": {}}, self.reference(1.0))["status"], "fail")

    def test_what_is_played_again(self):
        def check(phase, kind, ok=False):
            return {"phase": phase, "kind": kind, "ok": ok, "name": phase}
        v = {"checks": [check("2 torque", "reference"), check("3 velocity", "reference"), check("3 velocity", "limit"),
                        check("4 angle", "reference"), check("5 ff", "reference"), check("6 limits", "reference", ok=True)]}
        v["phases"] = dict.fromkeys(["2 torque", "3 velocity", "4 angle", "5 ff", "6 limits"])
        was = {"2 torque": "pass", "3 velocity": "pass", "4 angle": "fail"}
        self.assertEqual(spread.to_confirm(v, was, ["3 velocity"]), {"2 torque": 1, "3 velocity": 2, "5 ff": 1})  # a limit: 2 of 3
        v["checks"].append(dict(check("3 velocity", None), name="monitor overcurrent"))
        self.assertEqual(spread.to_confirm(v, was), {"2 torque": 1, "5 ff": 1})  # a monitor is never forgiven
        self.assertEqual(spread.to_confirm(v, was, ["2 torque", "3 velocity"]), {"2 torque": 1})  # 3 stops the run

    def test_undecided(self):
        need = {"a": 1, "b": 2, "c": 2}
        self.assertEqual(spread.undecided(need, {"a": 0, "b": 0, "c": 1}, 1), {"a", "b", "c"})
        self.assertEqual(spread.undecided(need, {"a": 1, "b": 0, "c": 1}, 2), {"c"})

    def test_varied(self):
        s = {"cfg": {"J": 2.0, "R": 1.0}}
        self.assertEqual(spread.varied(s, (1.001, 4))["cfg"], {"J": 2.002, "R": 1.0, "start_us": 4})
        self.assertEqual(spread.varied(s, (1, 0)), s)
        self.assertEqual(s["cfg"], {"J": 2.0, "R": 1.0})
        for k in (0, 1):
            self.assertFalse({c[k] for c in spread.CONFIRM} & {c[k] for c in spread.REFERENCE})

    def test_checks_that_dev_fails_now_and_then(self):
        def ref(*failed):
            return {"a": {"p1 T5 speed": {"ripple_pp": 1.0}, "_status": "pass", "_failed": list(failed)}}
        got = spread.add_spread(ref(), [ref("p2 T0 speed"), ref()])["a"]
        self.assertEqual(got["_unstable"], {"p2 T0 speed": 1})
        self.assertEqual(got["_failed"], ["p2 T0 speed"])
        self.assertNotIn("_failed", spread.add_spread(ref(), [ref()])["a"])
        self.assertNotIn("_unstable", spread.add_spread(ref("x"), [ref("x")])["a"])

    def confirmed(self, replays, first=None, unstable=None):
        """Status of a scenario of the examples suite with these replays; a run: speed ripple, or the name of a failed check."""
        def run_(x):
            if isinstance(x, str):
                return {"health": [{"name": x, "ok": False}], "measures": {}}
            return {"health": [], "measures": {"p1 T5 speed": {"quantity": "speed", "values": {"ripple_pp": x}}}}
        s = dict(self.S, id="a", cfg={"J": 1.0})
        ref = {"a": {"_status": "pass", "_optional": ["p1 T5 speed"], "_unstable": unstable or {}, "p1 T5 speed": {"ripple_pp": 1.0}}}
        results = {"a": run_(first)}
        verdicts = {"a": rs.judge(s, results["a"], ref["a"])}
        todo = iter(replays)
        rs.confirm([s], ref, results, verdicts, lambda batch, sub: {"a": run_(next(todo))})
        return verdicts["a"]["status"], len(list(todo))

    def test_how_often(self):
        n = len(spread.MANY)
        self.assertFalse(set(spread.MANY) & set(spread.REFERENCE + spread.CONFIRM))
        self.assertAlmostEqual(spread.rarer(0, n, n) * math.comb(2 * n, n), 1)
        self.assertEqual([spread.compare_often({"c": 10}, {"c": m}) for m in (0, 10, 15, n)],
                         [{"c": "better"}, {}, {}, {"c": "worse"}])
        name = "p2 T0 speed"
        s, ref = dict(self.S, id="a", cfg={"J": 1.0}), {"a": {"_status": "pass", "_often": {name: 10}}}
        for bad, status, better in ((0, "pass", [name]), (10, "pass", []), (n, "fail", [])):
            runs = iter([True] * bad + [False] * (n - bad))

            def play(batch, sub):
                return {x["id"]: {"health": [{"name": name, "ok": not next(runs)}], "measures": {}} for x in batch}
            v = {"a": {"status": "pass", "checks": []}}
            rs.judge_often([s], ref, v, play)
            self.assertEqual((v["a"]["status"], v["a"]["better"]), (status, better))

    def test_random_commands(self):
        """An overcurrent of a random sequence counts when it comes clearly more often than on dev, and only alone."""
        n, name, sid = len(spread.MANY), rs.CHANCE, rs.CHANCE_IN + "1"
        s = dict(self.S, id=sid, cfg={"J": 1.0})
        for dev, bad, more, status in ((2, 3, [], "pass"), (0, 1, [], "pass"), (2, n, [], "fail"), (None, 0, [], "fail"), (2, 3, ["run"], "fail")):
            runs = iter([True] * bad + [False] * (n - bad))

            def play(batch, sub):
                return {x["id"]: {"health": [{"name": name, "ok": not next(runs)}], "measures": {}} for x in batch}
            v = {sid: {"status": "fail", "checks": [{"name": c, "ok": False, "detail": ""} for c in [name] + more]}}
            rs.judge_chance([s], {sid: {} if dev is None else {"_chance": dev}}, v, play)
            self.assertEqual(v[sid]["status"], status)

    def test_later_start_with_a_pwm_sensor(self):
        for k in range(len(spread.CONFIRM)):
            self.assertEqual(spread.confirming({"cfg": {"J": 1.0}}, k)["cfg"]["start_us"], spread.CONFIRM[k][1])
            self.assertEqual(spread.confirming({"cfg": {"J": 1.0, "pin_mag_pwm": 2}}, k)["cfg"]["start_us"], spread.CONFIRM_PULSE[k])
            self.assertEqual(spread.confirming({"cfg": {"J": 1.0, "calc_us": 60}}, k)["cfg"]["calc_us"], 60 + spread.CONFIRM_CALC[k])
            self.assertNotIn("calc_us", spread.confirming({"cfg": {"J": 1.0}}, k)["cfg"])

    def test_played_again(self):
        self.assertEqual(self.confirmed([2.0, 1.0, 2.0], first=2.0), ("pass", 1))  # passes once: no third replay
        self.assertEqual(self.confirmed([2.0, 2.0, 2.0], first=2.0), ("fail", 0))
        self.assertEqual(self.confirmed(["run", "run", "run"], first=2.0), ("fail", 0))  # a crash proves nothing
        self.assertEqual(self.confirmed([1.0] * 3, first="monitor overcurrent"), ("fail", 3))  # never forgiven
        self.assertEqual(self.confirmed([1.0] * 3, first="p2 T0 speed", unstable={"p2 T0 speed": 1}), ("pass", 2))
        self.assertEqual(self.confirmed(["p2 T0 speed"] * 3, first="p2 T0 speed", unstable={"p2 T0 speed": 1}), ("fail", 0))
        # dev fails it in 3 of its 7 runs: not judged. A crash always is
        self.assertEqual(self.confirmed([], first="p2 T0 speed", unstable={"p2 T0 speed": 3}), ("pass", 0))
        self.assertEqual(self.confirmed(["run"] * 3, first="run", unstable={"run": 3})[0], "fail")
        over = "monitor overcurrent"
        self.assertEqual(self.confirmed([over] * 3, first=over, unstable={over: 3}), ("fail", 0))


class Combinations(unittest.TestCase):
    """Drivers and current sensors of the phased suite."""

    def test_phases_with_a_current_sensor(self):
        for driver, phases in (("3pwm", ""), ("3pwm_cs", "ab"), ("4pwm_cs", "ab"), ("hybrid_cs_bc", "bc"), ("3pwm_cs_abc", "abc")):
            self.assertEqual(phased.cs_phases({"driver": driver}), phases)


class Share(unittest.TestCase):
    """Runs that start the same way (suite/share.py)."""

    @staticmethod
    def run_of(tsim, commands, **cfg):
        return {"example": "x", "tsim": tsim, "phases": [], "commands": commands, "cfg": dict({"R": 1}, tsim=tsim, **cfg)}

    def test_only_the_same_program_and_settings(self):
        a, b, c, d = self.run_of(5, []), self.run_of(9, [(1, "T1")]), self.run_of(5, [], seed=2), dict(self.run_of(5, []), example="y")
        self.assertEqual(share.groups([a, b, c, d]), [[a, b], [c], [d]])

    def test_the_common_part_counts_once(self):
        a = self.run_of(5, [(1, "T1"), (3, "T2")])
        b = self.run_of(6, [(1, "T1"), (3, "T3")])
        c = self.run_of(4, [(2, "T1")])
        self.assertEqual(share.length([a]) - share.SETUP, 5)
        self.assertEqual(share.length([a, b]) - share.SETUP, 3 + 2 + 3)
        self.assertEqual(share.length([a, b, c]) - share.SETUP, 1 + 3 + 2 + 2 + 3)
        self.assertEqual(share.length([a, dict(a)]) - share.SETUP, 5)


class Split(unittest.TestCase):
    """The phased suite on several machines (suite/split.py)."""

    @staticmethod
    def run_of(motor, sensor, k, pwm=25000):
        return {"id": "phased/%s-%s-%d" % (motor, sensor, k), "tsim": 10.0, "example": "%s-%s" % (motor, sensor), "phases": [], "commands": [(0.1, "%%target %d" % k)],
                "combo": {"motor": motor, "sensor": sensor, "driver": "3pwm"},
                "cfg": {"pwm": pwm}, "phase_list": ["prologue", "3 velocity"], "start_phase": 0, "drive": "code"}

    def test_plan_gives_each_pair_to_one_machine(self):
        scen = [self.run_of(m, s, k, 50000 if m == "drone" else 25000)
                for m in ("hub", "drone") for s in ("hall", "hall_smooth", "encoder") for k in range(4)]
        p = split.plan(scen, 4)
        self.assertEqual(len(p), 4)
        self.assertEqual(sorted(u for m in p for u in m), sorted({split.unit(s) for s in scen}))
        # a drone pair is twice as long as a hub one: never two of them on the same machine
        self.assertEqual(max(sum(u.startswith("drone") for u in m) for m in p), 1)
        self.assertEqual(len(split.plan(scen, 50)), 6)

    def test_hybrid_steppers_are_apart(self):
        a, b = self.run_of("nema17", "encoder", 0), self.run_of("nema17", "encoder", 1)
        b["combo"]["driver"] = "hybrid_cs_ac"
        self.assertEqual([split.unit(s) for s in (a, b)], ["nema17-encoder", "nema17-encoder-hybrid"])

    def test_parts_give_the_order_of_one_machine_and_missing_runs_fail(self):
        scen = [self.run_of(m, "hall", k) for k in range(2) for m in ("hub", "drone")]
        ok = {"status": "pass", "checks": [], "phases": {}, "first_fail": None}
        cont = [dict(s, id=s["id"] + "~from4", round=1) for s in scen[:2]]
        with tempfile.TemporaryDirectory() as d:
            def part(name, runs, sha="abc"):
                split.save_part(os.path.join(d, name), {"repo": "r", "sha": sha, "path": "x"}, "dev", runs,
                                {s["id"]: ({}, ok) for s in runs})
            part("1.json", [scen[1], scen[3], cont[1]])
            part("2.json", [scen[0], cont[0]])  # scen[2] never played
            lib, label, order, results = split.load_parts(d, scen)
            self.assertEqual([s["id"] for s in order], [s["id"] for s in scen + cont])
            self.assertEqual([results[s["id"]][1]["status"] for s in scen], ["pass", "pass", "fail", "pass"])
            self.assertIn("no result", results[scen[2]["id"]][1]["checks"][0]["detail"])
            part("3.json", [scen[2]], sha="other")
            with self.assertRaises(SystemExit):
                split.load_parts(d, scen)

    def test_report_of_merged_parts(self):
        spec, variants = phased.load("phased.yaml"), phased.load("variants.yaml")["variants"]
        motors = phased.load("motors.yaml")["motors"]
        cs = phased.combos(spec, motors, variants)[:2]
        scen = [phased.make(c, spec["config_variants"], motors, variants, spec) for c in cs]
        ok = {"status": "pass", "checks": [], "phases": dict.fromkeys(scen[0]["phase_list"], "pass"), "first_fail": None,
              "known_bug": None, "dev": None, "init": {}}
        with tempfile.TemporaryDirectory() as d:
            split.save_part(os.path.join(d, "parts", "1.json"), {"repo": "r", "sha": "abc", "label": "dev"}, "dev", scen[:1],
                            {scen[0]["id"]: ({}, ok)})   # the second one was never played
            lib, label, order, results = split.load_parts(os.path.join(d, "parts"), scen)
            phased.write_report(d, lib, order, results, spec, cs, label)
            with open(os.path.join(d, "summary.json")) as f:
                summary = json.load(f)
        self.assertEqual([summary[s["id"]]["marks"] for s in scen], [s["marks"] for s in scen])
        self.assertEqual([summary[s["id"]]["status"] for s in scen], ["pass", "fail"])


class Builds(unittest.TestCase):
    def test_processor(self):
        """--build: with or without FPU, and what an STM32 asks for does not depend on it."""
        for how, arch, want, soft in (("computer", "no_fpu", "64", False), ("computer", "32", "32", False), ("computer", "f103", "f103", False),
                                      ("stm32", "64", "stm32", False), ("stm32", "32", "stm32", False), ("stm32", "checked", "stm32_checked", False),
                                      ("stm32", "no_fpu", "stm32-nofpu", True), ("stm32-nofpu", "64", "stm32-nofpu", True),
                                      ("stm32-nofpu", "checked", "stm32-nofpu_checked", True), ("stm32", "f103_irq", "stm32_f103_irq", True),
                                      ("stm32-nofpu", "g431", "stm32_g431", False)):
            got = build.arch_of(how, arch)
            self.assertEqual((got, build.no_fpu(got), "-mfloat-abi=soft" in build.ARCH_FLAGS[got]), (want, soft, soft))
            self.assertEqual(build.on_arm(how) or how == "computer", True)


class Unchanged(unittest.TestCase):
    """The tests that are not played because their program is the one of dev (suite/unchanged.py)."""

    def test_only_what_the_program_does_counts(self):
        code = "int f(int x) { return x * %s; }\nint unused(int x) { return x + %s; }\nint main(int n, char**) { return f(n); }\n"
        with tempfile.TemporaryDirectory() as d:
            def of(text):
                src, exe = os.path.join(d, "a.cpp"), os.path.join(d, "a")
                with open(src, "w") as f:
                    f.write(text)
                subprocess.run([build.CXX, "-O2", "-ffunction-sections", "-Wl,--gc-sections", "-o", exe, src], check=True)
                return unchanged.fingerprint(exe, "64")
            dev = of(code % (3, 1))
            self.assertEqual(of("// a comment\n" + code % (3, 1)), dev)
            self.assertEqual(of(code % (3, 2)), dev)  # a function that the program does not use
            self.assertNotEqual(of(code % (5, 1)), dev)

    def test_programs_in_common(self):
        dev = {"examples": {"a": "1", "b": "2"}, "phased": {"c": "3"}}
        self.assertEqual(unchanged.common({"examples": {"a": "1", "b": "x", "new": "2"}, "phased": {}}, dev), {"examples": ["a"], "phased": []})
        self.assertEqual(unchanged.common(dev, {}), {"examples": [], "phased": []})  # dev unknown: everything is played

    def test_result_of_dev(self):
        """Never a failure of the change, nor a fix."""
        s = {"id": "phased/x", "phase_list": ["prologue", "3 velocity"], "known_bugs": [{"match": "phased/x", "about": "bug 1"}]}
        for was, status in (("pass", "pass"), ("fail", "dev fails too"), ("known bug", "known bug")):
            ref = {"_status": was, "_phases": {"prologue": "pass", "3 velocity": "pass" if was == "pass" else "fail"}}
            v = unchanged.phased(s, ref)[1]
            self.assertEqual((v["status"], v["phases"], v["repaired"]), (status, ref["_phases"], []))
            self.assertEqual(v["known_bug"], "bug 1" if was == "known bug" else None)
            self.assertEqual(unchanged.example({"id": "x"}, ref)[1]["status"], status)

    def test_report_and_machines(self):
        spec, variants = phased.load("phased.yaml"), phased.load("variants.yaml")["variants"]
        motors = phased.load("motors.yaml")["motors"]
        cs = phased.combos(spec, motors, variants)[:4]
        scen = [phased.make(c, spec["config_variants"], motors, variants, spec) for c in cs]
        with tempfile.TemporaryDirectory() as d:
            with open(os.path.join(d, "same.json"), "w") as f:
                json.dump({"phased": sorted({s["example"] for s in scen})}, f)
            play, kept = unchanged.split(scen, unchanged.read(os.path.join(d, "same.json"), "phased"))
            self.assertEqual((play, kept), ([], scen))
            self.assertEqual(unchanged.split(scen, unchanged.read(None, "phased")), (scen, []))
            lib, _, played, results = split.load_parts(os.path.join(d, "none"), play, "o/r@abc")  # no machine at all
            order = phased.with_kept(scen, kept, played, results, {})
            phased.write_report(d, lib, order, results, spec, cs, "dev")
            with open(os.path.join(d, "summary.json")) as f:
                summary = json.load(f)
            with open(os.path.join(d, "report.md")) as f:
                self.assertIn("4 of the 4 tests were not played", f.read())
        self.assertEqual([(x["status"], x["same"]) for x in summary.values()], [("pass", True)] * 4)
        self.assertEqual((split.fewer(18, scen, scen), split.fewer(18, [], scen)), (18, 1))
        self.assertLess(split.fewer(18, scen[:1], scen), 18)


if __name__ == "__main__":
    unittest.main()
