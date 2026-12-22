"""Unit tests of suite/measures.py on signals whose answer is known, of the stop rule of suite/phased.py and of
suite/split.py."""
import math
import os
import sys
import tempfile
import unittest

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "suite"))
import measures  # noqa: E402
import phased  # noqa: E402
import split  # noqa: E402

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


class Split(unittest.TestCase):
    """The phased suite on several machines (suite/split.py)."""

    @staticmethod
    def run_of(motor, sensor, k, pwm=25000):
        return {"id": "phased/%s-%s-%d" % (motor, sensor, k), "combo": {"motor": motor, "sensor": sensor}, "tsim": 10.0,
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


if __name__ == "__main__":
    unittest.main()
