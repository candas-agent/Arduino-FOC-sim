"""Finds the tests that test nothing, in the runs of a finished suite (python3 suite/idle.py out/lib/runs).

    never turns   a speed or a move is asked for, the motor stays still for the whole run
    same as       two different scenarios give exactly the same motion and currents: one of them adds nothing (for a variant:
                  its settings have no effect)
    never read    a setting of the scenario that the simulator does not ask for (a name it does not know, a wire that is not
                  there)

What is meant to be so is listed in tests/idle.yaml with the reason; a reason that is no longer needed is reported too.
Exit code 1 when something is found that is not in the list.
"""
import argparse
import csv
import fnmatch
import hashlib
import json
import os
import re
import sys

import yaml

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
STILL = 0.05  # [rad/s] a motor that never turns faster does not turn


def _read(path):
    with open(path, errors="replace") as f:
        return f.read()


def asks_to_turn(cfg, letters):
    """A command of the scenario gives a target that is not 0 (letters: how the sketch calls its target)."""
    for line in cfg.splitlines():
        m = re.match(r"@\S+ ([A-Z])(-?[\d.]+)$", line)
        if m and m.group(1) in letters and float(m.group(2)) != 0:
            return True
    return False


def look(run_dir):
    """What is needed of one run: (digest of the trace, the motor turns, the settings never read)."""
    path = os.path.join(run_dir, "trace.csv")
    with open(path, "rb") as f:
        digest = hashlib.sha256(f.read()).hexdigest()
    with open(path) as f:
        turns = any(abs(float(row["w"])) > STILL for row in csv.DictReader(f))
    return digest, turns, [k for k in _read(os.path.join(run_dir, "unread.txt")).split()
                           if not k.startswith("mon_")]  # limits of the monitors: read when something goes over them


def find(runs, letters="AMTV"):
    """[(kind, scenario, detail)] for {scenario: its directory}."""
    found, seen = [], {}
    for sid, d in sorted(runs.items()):
        if not os.path.exists(os.path.join(d, "trace.csv")) or not os.path.exists(os.path.join(d, "unread.txt")):
            continue  # crashed or stopped: the suite already reports it
        digest, turns, unread = look(d)
        if not turns and asks_to_turn(_read(os.path.join(d, "scenario.cfg")), letters):
            found.append(("never turns", sid, ""))
        if digest in seen:
            found.append(("same as", sid, seen[digest]))
        seen.setdefault(digest, sid)
        found += [("never read", sid, k) for k in unread]
    return found


def judge(found, allowed):
    """(what is not in the list, the entries of the list that match nothing)."""
    used = set()

    def known(kind, sid, detail):
        for k, a in enumerate(allowed):
            if a["kind"] == kind and fnmatch.fnmatch(sid, a["match"]) and fnmatch.fnmatch(detail, a.get("detail", "*")):
                used.add(k)
                return True
        return False
    new = [x for x in found if not known(*x)]
    return new, [a for k, a in enumerate(allowed) if k not in used]


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("out", nargs="?", default=os.path.join(ROOT, "out"), help="output directory of suite/run_suite.py")
    args = ap.parse_args()
    results = json.loads(_read(os.path.join(args.out, "results.json")))["results"]
    runs = {sid: os.path.join(args.out, "lib", "runs", sid.replace("/", "__")) for sid in results}
    with open(os.path.join(ROOT, "tests", "idle.yaml")) as f:
        allowed = yaml.safe_load(f)["meant"]
    new, unused = judge(find(runs), allowed)
    for kind, sid, detail in new:
        print("%-12s %s %s" % (kind, sid, detail))
    if len(runs) > 800:  # the whole series only: a part of it does not need every entry
        for a in unused:
            print("not needed any more in tests/idle.yaml: %s %s" % (a["kind"], a["match"]))
    print("%d runs, %d tests that test nothing" % (len(runs), len(new)))
    return 1 if new else 0


if __name__ == "__main__":
    sys.exit(main())
