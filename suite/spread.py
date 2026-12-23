"""How much a result depends on nothing in particular: the same run with the inertia changed by a few 0.1 %.

Some runs are very sensitive (a light rotor that stops between two encoder edges, a stepper that resonates): a change
that has nothing to do with the quality of the control moves the ripple by a factor of two. So
- the reference holds what dev covers over REFERENCE_INERTIA (`_range`, `_optional`, `_unstable`: add_spread);
- a run that differs from dev only by a comparison with the reference is played again with CONFIRM_INERTIA: a phase
  that passes once is not a regression (phased.py: confirm). The checks with a limit of their own are never forgiven.
"""
import json
import re

REFERENCE_INERTIA = (0.997, 0.9985, 0.999, 1.001, 1.002, 1.003)
CONFIRM_INERTIA = (1.0005, 0.9995, 1.0015)  # not those of the reference


def with_inertia(s, factor):
    """The same scenario with the inertia of the motor changed. The gains stay those of the true motor."""
    return s if factor == 1 else dict(s, cfg=dict(s["cfg"], J=s["cfg"]["J"] * factor))


def add_spread(ref, others):
    """Adds to each run of the reference what the same runs of `others` (other inertias) cover:
    _range: {phase key: {measure: [min, max]}}, only where it moves by more than 1 %;
    _optional: the phase keys that are not measured every time (a speed that does not always settle);
    _unstable: the phases that pass or fail depending on the inertia."""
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
        unstable = [p for p in r["_phases"]
                    if {"pass", "fail"} <= {r["_phases"][p]} | {o["_phases"].get(p) for o in same}]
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
