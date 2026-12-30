"""Scenarios that start the same way: same program and same settings, so the same run until their first different command.
The simulator plays the common part once (sim/shared_start.h), start-up of the board included. --alone in run_suite.py and
phased.py: one run per scenario from power-up, as a check of this (the results must be the same bit for bit)."""
import multiprocessing

SETUP = 4.0  # simulated length of a typical setup() [s], only to share the work between machines


def _call(k):
    return _work[0](_work[1][k])


def on_all_processors(f, items, jobs=None):
    """[f(x) for x in items], in copies of this process: they already have everything f needs."""
    global _work
    if len(items) < 2:
        return [f(x) for x in items]
    _work = (f, items)
    with multiprocessing.get_context("fork").Pool(jobs) as pool:
        return pool.map(_call, range(len(items)), chunksize=1)


def groups(scen):
    """[[scenario, ...], ...]: those that can share their start."""
    out = {}
    for s in scen:
        # "cfg" is what goes in the scenario file; the run records more when a phase has a current target (write_cfg)
        fine = any(p["quantity"] == "iq" and p["target"] is not None for p in s["phases"])
        settings = tuple(sorted((k, float(v)) for k, v in s["cfg"].items() if k != "tsim"))
        out.setdefault((s["example"], fine, settings), []).append(s)
    return list(out.values())


def length(group):
    """Simulated time of a group [s]: each common part counts once."""
    def rest(runs, n, t0):  # runs: the same until t0, which is before their command n
        if len(runs) == 1:
            return runs[0]["tsim"] - t0
        nexts = {}
        for s in runs:
            nexts.setdefault(tuple(s["commands"][n]) if n < len(s["commands"]) else None, []).append(s)
        if len(nexts) == 1 and None not in nexts:
            return rest(runs, n + 1, t0)
        if set(nexts) == {None}:
            return max(s["tsim"] for s in runs) - t0
        t = max(t0, min(c[0] for c in nexts if c))
        return t - t0 + sum(rest(r, n, t) if c is None else rest(r, n + 1, t) for c, r in nexts.items())
    return SETUP + rest(group, 0, 0.0)
