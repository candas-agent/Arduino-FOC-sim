"""Unit tests of suite/measures.py on signals whose answer is known."""
import math
import os
import sys
import unittest

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "suite"))
import measures  # noqa: E402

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


if __name__ == "__main__":
    unittest.main()
