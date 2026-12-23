#!/usr/bin/env python3
"""Replays for the web page: the tests that a pull request breaks or fixes, played on dev and on dev with the change.

    python3 suite/replays.py --reports reports --out replays            # every pull request of the table
    python3 suite/replays.py --reports reports --out replays 529 573    # some of them

The tests are those of the reports (suite/upstream_prs.py): one per group, the one named in the column "Failing test" or
"Fixed test". Each is played by its own suite (run_suite.py, targeted.py, phased.py): same program, same scenario, same
simulated board. Nothing is played again in the browser: the page shows the recorded motion and what the library printed.

Writes <out>/index.js (the pull requests and their tests) and <out>/<number>/<k>.js (one test, both libraries): scripts
that call replays() and replay(), so that the page also opens from a disk.
A test without a motor (a calculation, a reading) or that does not compile has nothing to show: listed with "still".
"""
import argparse
import csv
import glob
import hashlib
import json
import os
import re
import subprocess
import sys
from concurrent.futures import ThreadPoolExecutor

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
TOGETHER = 0.12     # s: commands or messages closer than this are one step
RAMP = 0.3          # s: targets closer than this are one ramp
LOG_MAX = 400       # lines of a replay
RATE = 100          # samples per second of a replay (the suite records 1000)
KINDS = {"What passes on dev and fails with this change": "breaks",
         "What fails on dev and passes with this change": "fixes"}


def plain(cell):
    """A cell of a report without its links and marks."""
    cell = re.sub(r"\[([^\]]*)\]\([^)]*\)", r"\1", cell)
    return cell.replace("\u200b", "").replace("`", "").replace("**", "").replace("\\|", "|").strip()


def read_report(path):
    """Title, commit and tests of a report: [{suite, group, count, id, why, kind}]."""
    text = open(path, encoding="utf-8").read()
    pr, title = re.search(r"^# \[#(\d+)\]\([^)]*\) (.*)$", text, re.M).groups()
    commit = re.search(r"Commit `(\w+)`", text)
    tests, kind = [], None
    for ln in text.splitlines():
        if ln.startswith("## "):
            kind = KINDS.get(ln[3:].strip())
        elif kind and ln.startswith("| "):
            c = [plain(x) for x in re.split(r"(?<!\\)\|", ln)[1:-1]]
            if len(c) >= 5 and c[0] in ("examples", "targeted", "end-to-end") and "/" in c[3]:
                tests.append({"suite": c[0], "group": c[1], "count": int(c[2]), "id": c[3], "why": c[4], "kind": kind})
    return {"pr": int(pr), "title": plain(title), "sha": commit.group(1) if commit else "", "tests": tests}


def play(test, lib, work, cache):
    """Plays one test on one library. Returns the directory of the run, None when there is none."""
    out = os.path.join(work, hashlib.sha1((lib + " " + test["id"]).encode()).hexdigest()[:16])
    suite = {"examples": ["run_suite.py", "--series", "full", "--no-reference", "--plots", "none", "--cache", cache],
             "targeted": ["targeted.py", "--against", "none"],
             "end-to-end": ["phased.py", "--no-reference", "--no-continue", "--cache", cache]}[test["suite"]]
    find = lambda: next(iter(glob.glob(os.path.join(out, "**", "serial_timed.log"), recursive=True)), None)
    for _ in range(3):
        if find():
            break
        with open(out + ".log", "w") as log:
            subprocess.run([sys.executable, os.path.join(ROOT, "suite", suite[0]), *suite[1:], "--lib", lib, "--jobs", "1",
                            "--filter", test["id"], "--out", out], stdout=log, stderr=log,
                           env=dict(os.environ, SIM_TIMED_SERIAL="1"))
        if "cannot fetch" not in open(out + ".log").read():  # several runs fetching at once disturb each other
            break
    return os.path.dirname(find()) if find() else None


def recorded(d, marks=None):
    """The motion and the messages of a run: 100 samples per second."""
    t, w, a, i = [], [], [], []
    with open(os.path.join(d, "trace.csv")) as f:
        for r in csv.DictReader(f):
            try:
                x = [float(r[k]) for k in ("t", "w", "angle", "id", "iq")]
            except (TypeError, ValueError):  # a line cut by the end of the run
                continue
            t.append(x[0]); w.append(x[1]); a.append(x[2]); i.append((x[3] ** 2 + x[4] ** 2) ** 0.5)
    if len(t) < 2 or max(a) == min(a) and max(i) < 1e-6:
        return None
    out = {"w": [], "a": [], "i": []}
    k = 0
    for n in range(int(t[-1] * RATE) + 1):
        j = k
        while j < len(t) and t[j] < (n + 1) / RATE:
            j += 1
        if j > k:
            out["w"].append(sum(w[k:j]) / (j - k))
            out["a"].append(a[j - 1])
            out["i"].append(max(i[k:j]))
            k = j
        elif out["w"]:
            for v in out.values():
                v.append(v[-1])
    # finite numbers only: JSON has no NaN
    out = {q: [float("%.4g" % x) if abs(x) < 1e30 else None for x in v] if q != "a"
           else [round(x, 3) if abs(x) < 1e30 else None for x in v] for q, v in out.items()}
    info = dict(ln.strip().split("=") for ln in open(os.path.join(d, "info.txt")) if "=" in ln)
    ready = float(info.get("t_setup", -1))
    printed = []
    for ln in open(os.path.join(d, "serial_timed.log"), errors="replace"):
        at, _, x = ln.rstrip().partition(" ")
        if x.strip():
            printed.append([float(at), x.strip()[:200]])
    sent = []  # the commands of the scenario, timed from the end of setup()
    for ln in open(os.path.join(d, "serial.log"), errors="replace"):
        m = re.match(r"\[sim ([\d.]+) s\] (?:script: |> )?(.*)", ln)
        if m:
            sent.append([round(ready + float(m.group(1)), 3), m.group(2)])
    log = sorted([p + [0] for p in printed] + [c + [1] for c in sent], key=lambda x: (x[0], -x[2]))
    events = [[float(e["first"]), e["kind"]] for e in csv.DictReader(open(os.path.join(d, "events.csv")))]
    return dict(out, log=log[:LOG_MAX], steps=steps(printed, sent, ready, marks), events=events, ready=ready,
                end=float(info.get("t_end", t[-1])))


MODES = ["torque", "velocity", "angle", "velocity open loop", "angle open loop"]


def words(cmd):
    """A command in words when it is a target, a control mode or an enable (docs.simplefoc.com, Commander)."""
    m = re.match(r"[A-Z](-?[\d.]+)$", cmd)
    if m:
        return "target " + m.group(1)
    m = re.match(r"[A-Z](C[0-4]|E[01])$", cmd)
    if m:
        k = int(m.group(1)[1])
        return MODES[k] + " mode" if m.group(1)[0] == "C" else ["disable", "enable"][k]
    return cmd


def steps(printed, sent, ready, marks):
    """What the run is doing: [[start, text]], from what the library prints during the start-up, then from the commands."""
    out = [[0.0, "start-up"]]
    for at, x in printed:
        m = re.match(r"(?:MOT|CS): ?(.*[a-z])\.+$", x)
        if m and (ready < 0 or at <= ready) and m.group(1) != "Ready":
            if at - out[-1][0] < TOGETHER:
                out[-1][1] = m.group(1)
            else:
                out.append([at, m.group(1)])
    if ready >= 0:
        out.append([ready, "ready"])
    target = -9.0
    for at, x in sent:
        x, before = words(x), target
        if x.startswith("target "):
            target = at
            if at - before < RAMP:  # targets sent one after the other: one step
                out[-1][1] = re.sub(r"(ramp to|target) [^ ]+$", "ramp to " + x.split()[1], out[-1][1])
                continue
        if out[-1][0] >= ready and at - out[-1][0] < TOGETHER and out[-1][1] != "ready":
            out[-1][1] += ", " + x
        else:
            out.append([at, x])
    names = sorted((ready + t0, n.split(" ", 1)[-1]) for n, t0 in (marks or {}).items() if not n.startswith("_"))
    for s in out:
        name = [n for t0, n in names if t0 <= s[0] + 1e-3] if s[1] != "ready" and ready >= 0 else []
        if name:
            s[1] = name[-1] + ": " + s[1]
    return out


def marks_of(d, test_id):
    """The phases of an end-to-end run and their start after setup() (phased.py), None for the other suites."""
    path = os.path.join(d, "..", "..", "..", "summary.json")
    return json.load(open(path)).get(test_id, {}).get("marks") if os.path.exists(path) else None


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--reports", required=True, help="directory of the reports (pr-<number>.md)")
    ap.add_argument("--out", required=True)
    ap.add_argument("--work", default=os.path.join(ROOT, "out", "replays"), help="runs, kept: a second call only plays what is new")
    ap.add_argument("--cache", default=os.path.join(ROOT, ".cache"))
    ap.add_argument("--dev", default="dev", help="the version the reports compare with")
    ap.add_argument("--no-end-to-end", action="store_true", help="leave the end-to-end tests out (their results only count "
                    "on a 32-bit ARM machine)")
    ap.add_argument("--jobs", type=int, default=os.cpu_count() or 2)
    ap.add_argument("prs", nargs="*", type=int)
    a = ap.parse_args()
    os.makedirs(a.work, exist_ok=True)
    rows = [read_report(p) for p in glob.glob(os.path.join(a.reports, "pr-*.md"))]
    rows = sorted((r for r in rows if not a.prs or r["pr"] in a.prs), key=lambda r: -r["pr"])
    for r in rows:
        r["dev"] = a.dev
        r["tests"] = [t for t in r["tests"] if not (a.no_end_to_end and t["suite"] == "end-to-end")]
    todo = {}
    for r in rows:
        for t in r["tests"]:
            for lib in (a.dev, "%s+pull/%d" % (a.dev, r["pr"])):
                todo[lib, t["id"]] = t
    # the first test of each library fetches and compiles it, the others find it ready
    first = {}
    for (lib, i), t in todo.items():
        first.setdefault((lib, t["suite"]), (t, lib))
    dirs = {}

    def one(job):
        t, lib = job
        dirs[lib, t["id"]] = play(t, lib, a.work, a.cache)
        print("%s %s: %s" % (lib, t["id"], "played" if dirs[lib, t["id"]] else "nothing"), flush=True)

    for lib in sorted({k[0] for k in first}):  # one after the other: they share the cache
        for (l, s), job in first.items():
            if l == lib:
                one(job)
    with ThreadPoolExecutor(a.jobs) as pool:
        list(pool.map(one, [(t, lib) for (lib, i), t in todo.items() if (lib, i) not in dirs]))
    index = []
    for r in rows:
        d = os.path.join(a.out, str(r["pr"]))
        os.makedirs(d, exist_ok=True)
        for k, t in enumerate(r["tests"]):
            runs = [dirs[lib, t["id"]] for lib in (a.dev, "%s+pull/%d" % (a.dev, r["pr"]))]
            runs = [recorded(x, marks_of(x, t["id"])) if x else None for x in runs]
            if not any(runs):
                t["still"] = True
                continue
            with open(os.path.join(d, "%d.js" % k), "w") as f:
                f.write("replay(%s)\n" % json.dumps({"rate": RATE, "dev": runs[0], "pr": runs[1]}, separators=(",", ":")))
        index.append(r)
    with open(os.path.join(a.out, "index.js"), "w") as f:
        f.write("replays(%s)\n" % json.dumps(index, indent=1, ensure_ascii=False))


if __name__ == "__main__":
    main()
