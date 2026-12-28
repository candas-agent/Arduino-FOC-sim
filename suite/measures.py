"""Measures on a sampled signal, independent of the simulator (tested on known signals in selftest/).

A run is cut into phases by the setpoint changes (events). In each phase:
  - the signal settles when it stays inside a band around the target for `hold` seconds; the settling time is
    counted from the change (no settling: the phase "never settled");
  - transient measures (overshoot, settling time) come from the change to the settling;
  - steady-state measures (mean error, ripple) come from the end of the rise (rise_end) to the end of the phase.
A phase with a free target (no setpoint for this quantity, e.g. the speed in torque mode) settles when the signal
stays inside the band around its own final value.
"""
import math


def mean(xs):
    return sum(xs) / len(xs) if xs else math.nan


def sd(xs):
    if not xs:
        return math.nan
    m = mean(xs)
    return math.sqrt(max(0.0, sum((x - m) ** 2 for x in xs) / len(xs)))


def window(t, x, t0, t1):
    """Samples of x with t0 <= t < t1."""
    return [xi for ti, xi in zip(t, x) if t0 <= ti < t1]


def settle_time(t, x, t0, t1, target, band, hold):
    """First time ts in [t0, t1 - hold] from which |x - target| <= band holds for `hold` seconds (None: never)."""
    start = None
    for ti, xi in zip(t, x):
        if ti < t0:
            continue
        if ti >= t1:
            break
        if abs(xi - target) <= band:
            if start is None:
                start = ti
            if ti - start >= hold - 1e-12:
                return start
        else:
            start = None
    return None


def rise_end(t, x, ts, t1, hold, ref=None, band=math.inf):
    """End of the rise of a phase settled at ts: from there the signal stays for `hold` within the range that it covers
    during the second half of what is left (a jolt after that is ripple). At ts it has only just entered the settling
    band, and it may still cross that range while it swings: what is left of the rise would count as ripple, or not,
    depending on where one sample falls. The rise is over at the latest when the settled signal leaves twice the band
    around ref: a motor that stops for a moment after it settled is not still rising."""
    end = window(t, x, (ts + t1) / 2, t1)
    if not end:
        return ts
    lo, hi = min(end), max(end)
    start = None
    for ti, xi in zip(t, x):
        if ti < ts or ti >= t1:
            continue
        if ref is not None and abs(xi - ref) > 2 * band:
            return start if start is not None else ts
        if not lo <= xi <= hi:
            start = None
        elif start is None:
            start = ti
        elif ti - start >= hold:
            break
    return start


def rise_time(t, x, t0, target):
    """Time from 10 to 90 % of the way from the value at t0 to the target (None: not reached, or no step)."""
    seg = [(ti, xi) for ti, xi in zip(t, x) if ti >= t0]
    if not seg or seg[0][1] == target:
        return None
    x0, at = seg[0][1], []
    for part in (0.1, 0.9):
        at.append(next((ti for ti, xi in seg if (xi - x0) / (target - x0) >= part), None))
    return at[1] - at[0] if at[1] is not None else None


def last_entry(t, x, t0, target, band):
    """Time from t0 to the last entry in the band around the target (None: still out of it at the end)."""
    seg = [(ti, xi) for ti, xi in zip(t, x) if ti >= t0]
    out = [k for k, (_, xi) in enumerate(seg) if abs(xi - target) > band]
    if not out:
        return 0.0 if seg else None
    return seg[out[-1] + 1][0] - t0 if out[-1] + 1 < len(seg) else None


def overshoot_pct(t, x, t0, t1, before, target):
    """Largest excursion beyond the target, in the direction of the step, in % of the step size (0 if none)."""
    step = target - before
    if step == 0:
        return 0.0
    sgn = 1 if step > 0 else -1
    ex = max(((xi - target) * sgn for xi in window(t, x, t0, t1)), default=0.0)
    return max(0.0, ex) / abs(step) * 100


def phase_measures(t, x, t0, t1, target, before, band_rel, band_abs, hold, min_steady=0.2, end_guard=0.0,
                   settle_from=None):
    """Measures of one phase [t0, t1) of signal x. target None = free target (settles on its own final value).
    settle_from: settling searched and timed from there (end of a ramp) instead of t0."""
    ts0 = t0 if settle_from is None else settle_from
    seg = window(t, x, t0, t1)
    if not seg:
        return {"settled": False, "reason": "no samples"}
    free = target is None
    if free:
        tail = window(t, x, t1 - max(hold, 0.2 * (t1 - t0)), t1)
        ref = mean(tail)
    else:
        ref = target
    band = band_rel * abs(ref) + band_abs
    ts = settle_time(t, x, ts0, t1, ref, band, hold)
    out = {"band": band}
    if ts is None:
        out.update(settled=False, reason="never settled within %.3g of %.4g" % (band, ref))
        return out
    s1 = t1 - end_guard
    start = rise_end(t, x, ts, s1, hold, ref, band)
    steady = window(t, x, start, s1)
    out["settled"] = True
    out["settling_time"] = ts - ts0
    if s1 - ts < min_steady or len(steady) < 2:
        out["short_steady"] = True
        start = ts
        steady = window(t, x, ts, t1)
    out["steady_from"] = start
    out["mean"] = mean(steady)
    out["ripple_pp"] = max(steady) - min(steady)
    out["ripple_rms"] = sd(steady)
    if not free:
        out["mean_error"] = out["mean"] - target
        if before is not None:
            out["overshoot_pct"] = overshoot_pct(t, x, t0, t1, before, target)
    return out
