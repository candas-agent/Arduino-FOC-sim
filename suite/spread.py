"""How much a result depends on nothing in particular: the same run with the inertia changed by a few 0.1 %, on a board
that starts a few microseconds later.

Some runs are very sensitive (a light rotor that stops between two encoder edges, a stepper that resonates): a change
that has nothing to do with the quality of the control moves the ripple by a factor of two. One more call to micros() is
enough: it takes 1 us, and everything after it happens at another instant of the PWM period. So
- the reference holds what dev covers over REFERENCE (`_range`, `_optional`, `_unstable`: add_spread);
- a run that differs from dev only by a comparison with the reference is played again with CONFIRM: a phase that passes
  once is not a regression (phased.py and run_suite.py: confirm). The checks with a limit of their own are never
  forgiven, except those that dev itself fails now and then (`_unstable`): never judged in the phased suite; in the
  examples suite, played again too, or not judged when dev fails them in OFTEN of its 7 runs.
"""
import json
import re

# (factor on the inertia, later start [us]: all within one PWM period)
REFERENCE = ((0.997, 4), (0.9985, 9), (0.999, 15), (1.001, 22), (1.002, 28), (1.003, 35))
CONFIRM = ((1.0005, 2), (0.9995, 12), (1.0015, 25))  # not those of the reference
# A check that dev fails in so many of its 7 runs (REFERENCE and the normal one) cannot tell two versions apart
OFTEN = 3


def varied(s, change):
    """The same scenario with another inertia and start. The gains stay those of the true motor."""
    factor, start = change
    more = dict({"J": s["cfg"]["J"] * factor} if factor != 1 else {}, **({"start_us": start} if start else {}))
    return dict(s, cfg=dict(s["cfg"], **more)) if more else s


def add_spread(ref, others):
    """Adds to each run of the reference what the same runs of `others` (varied) cover:
    _range: {phase key: {measure: [min, max]}}, only where it moves by more than 1 %;
    _optional: the phase keys that are not measured every time (a speed that does not always settle);
    _unstable: the phases that pass or fail depending on the variation; without phases (examples suite), the checks with
    a limit of their own that fail in some of the runs only (_failed: those of each run). With how many runs fail."""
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
        for k, x in (("_range", rng), ("_optional", sorted(optional)), ("_unstable", unstable)):
            r.pop(k, None)
            if x:
                r[k] = x
    return ref


def to_confirm(v, was, blocking=()):
    """The phases that fail here, not in the reference run (`was`: its phases), and only by comparison with it. None
    after a phase of `blocking` that fails for another reason: that one stops the run whatever the next ones do."""
    bad = {}
    for c in v["checks"]:
        if not c["ok"]:
            bad.setdefault(c["phase"], []).append(c.get("kind") == "reference")
    new = [p for p in v["phases"] if p in bad and (was or {}).get(p) != "fail"]
    stop = next((k for k, p in enumerate(new) if p in blocking and not all(bad[p])), len(new))
    return {p for p in new[:stop] if all(bad[p])}


def save(path, reference):
    """Writes the reference, a range on one line."""
    text = json.dumps(reference, indent=1, sort_keys=True)
    with open(path, "w") as f:
        f.write(re.sub(r"\[\s+([-+.\de]+),\s+([-+.\de]+)\s+\]", r"[\1, \2]", text))
