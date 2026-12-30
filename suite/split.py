"""Phased suite on several machines: the share of each machine, one report at the end.

    phased.py --plan 18 --plan-out plan.json    # who plays what: groups of motor-sensor pairs of about the same length
    phased.py --only gimbal-hall,hub-encoder --part parts/1.json   # on each machine
    phased.py --merge parts                     # the report of the whole suite, as if one machine had played it
"""
import glob
import json
import math
import os

import share

# what a report needs to know of a run
RUN_KEYS = ("id", "combo", "drive", "phase_list", "phases", "start_phase", "parent", "round", "marks")


# ------------------------------------------------------------------------------------------------ share of each machine
def unit(s):
    """Runs that stay together: same motor and sensor (a Commander run is compared with its code run). The hybrid
    steppers are apart: with them the steppers with an encoder would be twice as long as the next group. --stm32: also
    the same board."""
    c = s["combo"]
    return "%s%s-%s%s" % (c["group"] + "/" if "group" in c else "", c["motor"], c["sensor"], "-hybrid" if c["driver"].startswith("hybrid") else "")


def work(scen):
    """Length of these runs, see plan()."""
    return sum(share.length(g) * g[0]["cfg"]["pwm"] for g in share.groups(scen))


def fewer(machines, scen, whole):
    """How many machines for a part of the runs, so that each one has as much to do as with all of them."""
    return max(1, math.ceil(machines * work(scen) / work(whole)))


def plan(scen, machines):
    """[[unit, ...], ...], one list per machine: the longest unit first, each to the machine with the least to do.
    Length of a run: simulated time (once for what several runs share) x PWM frequency (one simulation step per PWM period)."""
    cost, runs = {}, {}
    for s in scen:
        runs.setdefault(unit(s), []).append(s)
    for u, r in runs.items():
        cost[u] = work(r)
    bins = [[0, []] for _ in range(min(machines, len(cost)))]
    for u in sorted(cost, key=lambda u: (-cost[u], u)):
        b = min(bins, key=lambda b: b[0])
        b[0] += cost[u]
        b[1].append(u)
    return [b[1] for b in bins]


# ------------------------------------------------------------------------------------------------ results
def save_part(path, lib, ref_label, scen, results):
    """The results of one machine: what the report needs, without the measures and the traces."""
    runs = [{"run": {k: s[k] for k in RUN_KEYS if k in s},
             "build_error": results[s["id"]][0].get("build_error"), "verdict": results[s["id"]][1]} for s in scen]
    os.makedirs(os.path.dirname(os.path.abspath(path)), exist_ok=True)
    with open(path, "w") as f:
        json.dump({"library": {k: v for k, v in lib.items() if k != "path"}, "reference": ref_label, "runs": runs}, f)


def load_parts(directory, scen, spec=""):
    """(library, reference label, runs, results) of all the parts, in the order of a run on one machine. A run of
    `scen` that is in no part (its machine stopped) is a failed run."""
    files = sorted(glob.glob(os.path.join(directory, "**", "*.json"), recursive=True))
    parts = []
    for p in files:
        with open(p) as f:
            parts.append(json.load(f))
    if not parts and not scen:  # nothing had to be played: every program is the one of dev (unchanged.py)
        repo, _, sha = spec.rpartition("@")
        return {"repo": repo, "sha": sha, "label": spec}, None, [], {}
    if not parts:
        raise SystemExit("no result in %s" % directory)
    if len({(p["library"]["repo"], p["library"]["sha"], p["reference"]) for p in parts}) > 1:
        raise SystemExit("the parts do not test the same library version")
    lib = dict(parts[0]["library"])
    errors = {k: e for p in parts for k, e in (p["library"].get("build_errors") or {}).items()}
    if errors:
        lib["build_errors"] = errors
    runs, results = {}, {}
    for p in parts:
        for r in p["runs"]:
            if r["run"]["id"] in runs:
                raise SystemExit("%s is in two parts" % r["run"]["id"])
            runs[r["run"]["id"]] = r["run"]
            results[r["run"]["id"]] = ({"build_error": r["build_error"]} if r["build_error"] else {}, r["verdict"])
    rank = {s["id"]: k for k, s in enumerate(scen)}
    unknown = [i for i in runs if i.split("~from")[0] not in rank]
    if unknown:
        raise SystemExit("not in this suite: %s" % ", ".join(unknown[:5]))
    for s in scen:
        if s["id"] not in runs:
            runs[s["id"]] = s
            results[s["id"]] = ({}, {
                "status": "fail", "phases": dict.fromkeys(s["phase_list"], "not played"), "first_fail": "prologue",
                "stopped_by": None, "known_bug": None, "dev": None, "init": {},
                "checks": [{"name": "run", "ok": False, "phase": "prologue",
                            "detail": "no result: the machine that had to play it stopped before the end"}]})
    # continuations: after all the complete runs, one round after the other
    order = sorted(runs.values(), key=lambda s: (s.get("round", 0), rank[s["id"].split("~from")[0]]))
    return lib, parts[0]["reference"], order, results
