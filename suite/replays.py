#!/usr/bin/env python3
"""Replays: the tests that a pull request breaks or fixes, shown on dev and with the change in a web page
(docs/replays.md).

    python3 suite/upstream_prs.py --prs 123 --phased    # its report, needed first
    python3 suite/replays.py 123                        # plays its tests, writes the page out/site/pr/123/index.html

The tests are those of the report: one per group, the one named in the column "Failing test" or "Fixed test". Each is
played by its own suite (run_suite.py, targeted.py, phased.py): same program, same scenario, same simulated board.
Nothing is computed in the browser: the page (replay/index.html) shows the recorded motion and what the library printed.
A test without a motor (a calculation, a reading) or that does not compile has nothing to show.

On GitHub (.github/workflows/replay.yml) an ARM machine records (--record) and another one makes the page (--page).
Recorded: <out>/index.js (the pull request and its tests) and <out>/<number>/<k>.js (one test, both libraries): scripts
that call replays() and replay(), so that the page also opens from a disk.
"""
import argparse
import csv
import glob
import hashlib
import html
import json
import os
import re
import shutil
import subprocess
import sys
from concurrent.futures import ThreadPoolExecutor

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import library  # noqa: E402
import upstream_prs  # noqa: E402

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
    return html.unescape(cell).replace("\u200b", "").replace("`", "").replace("**", "").replace("\\|", "|").strip()


def read_report(path):
    """Title, commit and tests of a report: [{suite, group, count, id, why, kind}]."""
    text = open(path, encoding="utf-8").read()
    pr, title = re.search(r"^# \[#(\d+)\]\([^)]*\) (.*)$", text, re.M).groups()
    commit, dev = re.search(r"Commit `(\w+)`", text), re.search(r"Merges into dev `(\w+)`", text)
    tests, kind = [], None
    for ln in text.splitlines():
        if ln.startswith("## "):
            kind = KINDS.get(ln[3:].strip())
        elif kind and ln.startswith("| "):
            c = [plain(x) for x in re.split(r"(?<!\\)\|", ln)[1:-1]]
            if len(c) >= 5 and c[0] in ("examples", "targeted", "end-to-end") and "/" in c[3]:
                tests.append({"suite": c[0], "group": c[1], "count": int(c[2]), "id": c[3], "why": c[4], "kind": kind})
    return {"pr": int(pr), "title": plain(title), "sha": commit.group(1), "dev": dev.group(1), "tests": tests}


def play(test, lib, work, cache, build):
    """Plays one test on one library. Returns the directory of the run, None when there is none."""
    out = os.path.join(work, hashlib.sha1(" ".join((lib, test["id"], build)).encode()).hexdigest()[:16])
    suite = {"examples": ["run_suite.py", "--series", "full", "--no-reference", "--plots", "none", "--cache", cache],
             "targeted": ["targeted.py", "--against", "none"],
             "end-to-end": ["phased.py", "--no-reference", "--no-continue", "--cache", cache]}[test["suite"]]
    find = lambda: next(iter(glob.glob(os.path.join(out, "**", "serial_timed.log"), recursive=True)), None)
    for _ in range(3):
        if find():
            break
        with open(out + ".log", "w") as log:
            subprocess.run([sys.executable, os.path.join(ROOT, "suite", suite[0]), *suite[1:], "--lib", lib, "--jobs", "1",
                            "--build", build, "--filter", test["id"], "--out", out], stdout=log, stderr=log,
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


def find_report(directory, pr):
    """The report of a pull request, in the results of upstream_prs.py or as pr-<number>.md."""
    for name in ("pr-%d/overview.md" % pr, "pr-%d.md" % pr):
        if os.path.exists(os.path.join(directory, name)):
            return os.path.join(directory, name)
    sys.exit("no report of pull request %d in %s: first run upstream_prs.py --prs %d (on GitHub: Upstream pull requests)" % (pr, directory, pr))


def record(a):
    """Plays the tests of the report on dev and with the change, at the commits of the report. Returns whether there is
    something to show."""
    r = read_report(find_report(a.reports, a.pr))
    if a.no_end_to_end:
        r["tests"] = [t for t in r["tests"] if t["suite"] != "end-to-end"]
    for k in ("dev", "sha"):
        if len(r[k]) < 40:  # the report has the first characters, git wants them all
            r[k] = upstream_prs.api("repos/%s/commits/%s" % (a.repo, r[k]))["sha"]
    r["build"] = a.build
    libs = ["%s@%s" % (a.repo, r["dev"]), "%s@%s+%s" % (a.repo, r["dev"], r["sha"])]
    os.makedirs(a.work, exist_ok=True)
    dirs = {}

    def one(job):
        t, lib = job
        dirs[lib, t["id"]] = play(t, lib, a.work, a.cache, a.build)
        print("%s, %s: %s" % ("dev" if lib == libs[0] else "#%d" % a.pr, t["id"], "played" if dirs[lib, t["id"]] else "nothing recorded"), flush=True)

    # the first test of each suite fetches the library and compiles the simulator, the others find them ready
    first = list({t["suite"]: t for t in reversed(r["tests"])}.values())
    for lib in libs:
        for t in first:
            one((t, lib))
    with ThreadPoolExecutor(a.jobs) as pool:
        list(pool.map(one, [(t, lib) for t in r["tests"] if t not in first for lib in libs]))
    shutil.rmtree(a.out, ignore_errors=True)
    os.makedirs(os.path.join(a.out, str(a.pr)))
    for k, t in enumerate(r["tests"]):
        runs = [dirs[lib, t["id"]] for lib in libs]
        runs = [recorded(x, marks_of(x, t["id"])) if x else None for x in runs]
        if any(runs):
            call(os.path.join(a.out, str(a.pr), "%d.js" % k), "replay", {"rate": RATE, "dev": runs[0], "pr": runs[1]})
        else:
            t["still"] = True
    call(os.path.join(a.out, "index.js"), "replays", [r])
    return any("still" not in t for t in r["tests"])


def call(path, name, data):
    with open(path, "w", encoding="utf-8") as f:
        f.write("%s(%s)\n" % (name, json.dumps(data, separators=(",", ":"))))


def called(path):
    """The data of a recorded file. Read as data and written again before it goes in a page: the machine that recorded it
    ran the code of a pull request."""
    text = open(path, encoding="utf-8").read()
    return json.loads(text[text.index("(") + 1:text.rindex(")")])


def make_page(a):
    """<site>/pr/<number>/, and the list of the pages of the site."""
    r = called(os.path.join(a.out, "index.js"))[0]
    if r["pr"] != a.pr:
        sys.exit("%s holds pull request %s" % (a.out, r["pr"]))
    d = os.path.join(a.site, "pr", str(a.pr))
    shutil.rmtree(d, ignore_errors=True)
    os.makedirs(os.path.join(d, str(a.pr)))
    shutil.copy(os.path.join(ROOT, "replay", "index.html"), d)
    call(os.path.join(d, "index.js"), "replays", [r])
    for k, t in enumerate(r["tests"]):
        if "still" not in t:
            call(os.path.join(d, str(a.pr), "%d.js" % k), "replay", called(os.path.join(a.out, str(a.pr), "%d.js" % k)))
    pages = sorted((called(f)[0] for f in glob.glob(os.path.join(a.site, "pr", "*", "index.js"))), key=lambda x: -x["pr"])
    with open(os.path.join(ROOT, "replay", "list.html"), encoding="utf-8") as f:
        text = f.read()
    rows = ['<li><a href="pr/%d/">#%d %s</a></li>' % (x["pr"], x["pr"], html.escape(x["title"])) for x in pages]
    with open(os.path.join(a.site, "index.html"), "w", encoding="utf-8") as f:
        f.write(text.replace("<!-- pages -->", "\n".join(rows)))
    print("page: %s" % os.path.join(d, "index.html"))


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("pr", type=int, help="number of the pull request")
    ap.add_argument("--repo", default=library.DEFAULT_REPO)
    ap.add_argument("--reports", default=os.path.join(ROOT, "out", "prs"), help="results of upstream_prs.py")
    ap.add_argument("--out", default=os.path.join(ROOT, "out", "replay"), help="what is recorded")
    ap.add_argument("--site", default=os.path.join(ROOT, "out", "site"), help="where the page goes, next to those of other pull requests")
    ap.add_argument("--work", default=os.path.join(ROOT, "out", "replay_runs"), help="runs, kept: a second call only plays what is new")
    ap.add_argument("--cache", default=os.path.join(ROOT, ".cache"))
    ap.add_argument("--build", choices=["computer", "stm32"], default="computer",
                    help="stm32: everything compiled as for a board, run by an ARM machine (docs/phased.md)")
    ap.add_argument("--no-end-to-end", action="store_true", help="leave the end-to-end tests out")
    ap.add_argument("--jobs", type=int, default=os.cpu_count() or 2)
    g = ap.add_mutually_exclusive_group()
    g.add_argument("--record", action="store_true", help="only play and record")
    g.add_argument("--page", action="store_true", help="only make the page of what is recorded")
    a = ap.parse_args()
    if not a.page and not record(a):
        sys.exit("nothing to replay for pull request %d: no test with a motor changes" % a.pr)
    if not a.record:
        make_page(a)


if __name__ == "__main__":
    main()
