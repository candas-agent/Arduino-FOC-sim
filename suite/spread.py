"""How much a result depends on nothing in particular: the same run with the inertia changed by a few 0.1 %, on a board
that starts a few microseconds later.

Some runs are very sensitive (a light rotor that stops between two encoder edges, a stepper that resonates): a change
that has nothing to do with the quality of the control moves the ripple by a factor of two. One more call to micros() is
enough: it takes 1 us, and everything after it happens at another instant of the PWM period. So
- the reference holds what dev covers over REFERENCE (`_range`, `_optional`, `_unstable`: add_spread);
- a run that fails is played again with CONFIRM (phased.py and run_suite.py: confirm). A phase that fails only by
  comparison with the reference is not a regression when it passes once; one that fails a limit of its own, when it passes
  MOST of the time: dev itself fails such a limit in 1 run out of 20 here and there. A crash, a stopped run and the
  monitors (overcurrent...) are never forgiven (may_vary);
- what dev itself fails now and then (`_unstable`) is never judged in the phased suite; in the examples suite it is
  played again too. A check that dev fails in OFTEN of its 7 runs says nothing on a single run: the scenario is then
  played with the changes MANY, and the number of failures is compared with the one of dev (`_often`: rarer, count_often).
"""
import json
import math
import re

# (factor on the inertia, later start [us]: all within one PWM period)
REFERENCE = ((0.997, 4), (0.9985, 9), (0.999, 15), (1.001, 22), (1.002, 28), (1.003, 35))
# --stm32: also a zero of the current read one step of the ADC (12 bits of 3.3 V) lower or higher, in turn. dev is one step
# off itself, and a change that corrects it must not look like a regression: the targeted tests stm32_* check the zero
BOARD_SHIFT = 3.3 / 4096
CONFIRM = ((1.0005, 2), (0.9995, 12), (1.0015, 25))  # not those of the reference
CONFIRM_CALC = (1.5, -2, 3)  # [us] and longer or shorter calculations (calc_us): a call of micros() more or less in each loop
CONFIRM_PULSE = (150, 480, 800)  # [us] later start with a PWM sensor: the loop waits for its pulses, one every 1.09 ms
MOST = 2  # runs of CONFIRM that must pass when a limit failed
# A check that dev fails in so many of its 7 runs (REFERENCE and the normal one) cannot tell two versions apart
OFTEN = 3
# 20 runs for those: other starts within three PWM periods, half of them with a slightly different inertia
MANY = tuple((1 + (k % 5 - 2) * 4e-4, 1 + 7.3 * k) for k in range(20))
CHANCE = 0.001  # probability of such a difference between two versions that are the same: about 10 runs of 20


def varied(s, change):
    """The same scenario with another inertia and start. The gains stay those of the true motor."""
    factor, start = change
    more = dict({"J": s["cfg"]["J"] * factor} if factor != 1 else {}, **({"start_us": start} if start else {}))
    return dict(s, cfg=dict(s["cfg"], **more)) if more else s


def reference(s, k):
    """The scenario for the run number k of REFERENCE."""
    v = varied(s, REFERENCE[k])
    if "board" in s.get("combo", {}):
        v = dict(v, cfg=dict(v["cfg"], cs_shift=round(BOARD_SHIFT * (1 if k % 2 else -1), 9)))
    return v


def confirming(s, k):
    """The scenario for the run number k of CONFIRM. With a PWM sensor, what counts is the instant in its period."""
    factor, start = CONFIRM[k]
    s = varied(s, (factor, CONFIRM_PULSE[k] if "pin_mag_pwm" in s["cfg"] else start))
    calc = s["cfg"].get("calc_us")
    return dict(s, cfg=dict(s["cfg"], calc_us=calc + CONFIRM_CALC[k])) if calc else s


def add_spread(ref, others):
    """Adds to each run of the reference what the same runs of `others` (varied) cover:
    _range: {phase key: {measure: [min, max]}}, only where it moves by more than 1 %;
    _optional: the phase keys that are not measured every time (a speed that does not always settle);
    _unstable: the phases that pass or fail depending on the variation; without phases (examples suite), the checks with
    a limit of their own that fail in some of the runs only. With how many runs fail;
    _failed: every check with a limit of its own that fails in one run or more (examples suite)."""
    for sid, r in ref.items():
        same = [o[sid] for o in others if sid in o]
        rng, optional = {}, []
        for key in [k for k in r if not k.startswith("_")]:
            there = [o[key] for o in same if key in o]
            if len(there) < len(same):
                optional.append(key)
            for name, x in r[key].items():
                if x is None:
                    continue
                xs = [x] + [o[name] for o in there if o.get(name) is not None]
                if max(xs) - min(xs) > 0.01 * abs(x):
                    rng.setdefault(key, {})[name] = [float("%.6g" % min(xs)), float("%.6g" % max(xs))]
        if "_phases" in r:
            seen = {p: [o["_phases"].get(p) for o in [r] + same] for p in r["_phases"]}
            unstable = {p: x.count("fail") for p, x in seen.items() if {"pass", "fail"} <= set(x)}
        else:
            lists = [set(o.pop("_failed", ())) for o in [r] + same]
            unstable = {c: sum(c in x for x in lists) for c in sorted(set().union(*lists) - set.intersection(*lists))}
            if set().union(*lists):
                r["_failed"] = sorted(set().union(*lists))
        for k, x in (("_range", rng), ("_optional", sorted(optional)), ("_unstable", unstable)):
            r.pop(k, None)
            if x:
                r[k] = x
    return ref


def rarer(few, many, n):
    """Probability that a version fails `few` times or less out of n, and another one that is the same `many` or more
    (Fisher's exact test)."""
    total = few + many
    ways = [math.comb(n, x) * math.comb(n, total - x) for x in range(max(0, total - n), min(n, total) + 1)]
    return sum(w for x, w in enumerate(ways, max(0, total - n)) if x <= few) / sum(ways)


def compare_often(dev, now):
    """{check: "worse" or "better"} from the failures of dev and of this version, each over MANY: {check: failures}."""
    n, out = len(MANY), {}
    for c, k in dev.items():
        m = now.get(c, 0)
        if m != k and rarer(min(k, m), max(k, m), n) < CHANCE:
            out[c] = "worse" if m > k else "better"
    return out


def may_vary(c):
    """A failed check on a measure, which may depend on details: not a crash, a stopped run, a monitor, a wrong reply."""
    return c.get("kind") in ("reference", "limit") or (c.get("detail") or "").startswith("never settled")


def needed(checks):
    """How many runs of CONFIRM must pass for these failed checks not to count."""
    return 1 if all(c.get("kind") == "reference" for c in checks) else MOST


def undecided(need, passed, played):
    """The steps ({step: runs of CONFIRM that must pass}) that still may pass often enough, and did not yet."""
    return {p for p, n in need.items() if passed[p] < n <= passed[p] + len(CONFIRM) - played}


def to_confirm(v, was, blocking=()):
    """{phase: runs of CONFIRM that must pass}: the phases that fail here, not in the reference run (`was`: its phases), and
    that may depend on details. None after a phase of `blocking` that fails for another reason: that one stops the run
    whatever the next ones do."""
    bad = {}
    for c in v["checks"]:
        if not c["ok"]:
            bad.setdefault(c["phase"], []).append(c)
    new = [p for p in v["phases"] if p in bad and (was or {}).get(p) != "fail"]
    sure = {p for p in new if not all(may_vary(c) for c in bad[p])}
    stop = next((k for k, p in enumerate(new) if p in blocking and p in sure), len(new))
    return {p: needed(bad[p]) for p in new[:stop] if p not in sure}


def save(path, reference):
    """Writes the reference, a range on one line."""
    text = json.dumps(reference, indent=1, sort_keys=True)
    with open(path, "w") as f:
        f.write(re.sub(r"\[\s+([-+.\de]+),\s+([-+.\de]+)\s+\]", r"[\1, \2]", text))
