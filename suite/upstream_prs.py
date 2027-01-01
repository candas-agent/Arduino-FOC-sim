#!/usr/bin/env python3
"""All the open pull requests of the library in one table: what each one breaks and fixes compared with dev, and one
report per pull request (docs/pull-requests.md).

Each pull request is merged into today's dev on this computer (nothing is written on GitHub), then goes through the
three suites: examples (full series), targeted tests, end-to-end (phased.py, long: --phased); one that is about the
current also plays the end-to-end runs that measure it with a low-side sense (phased.py --low-side). One that changes the
STM32 code plays end-to-end runs on simulated STM32 (phased.py --stm32), with or without --phased. One that changes no code
the suites compile (tests/paths.yaml) is listed, not played. One already tested with the same dev, the same commit and
the same tests keeps its result (state.json), unless --again.

    python3 suite/upstream_prs.py                       # all of them, on this computer (15 min each on 4 cores)
    python3 suite/upstream_prs.py --prs 123,456 --phased
    python3 suite/upstream_prs.py --repo simplefoc/Arduino-FOC-drivers    # those of the drivers library
The drivers library: its pull requests are merged into its own dev, and play only the tests that compile a folder they change, with
the version of the main library that made the stored references.
Reports: out/prs/summary.md (the table), out/prs/pr-<N>/overview.md and the report of each suite next to it.

On GitHub, one machine per step (.github/workflows/upstream-prs.yml): --plan, then the shares of the
suites on ARM machines, then --report N, then --table.
A GITHUB_TOKEN in the environment adds the result of the library's own checks (it compiles for the boards).
"""
import argparse
import datetime
import functools
import glob
import hashlib
import json
import math
import os
import re
import subprocess
import sys
import urllib.error
import urllib.request

import yaml

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import build  # noqa: E402
import library  # noqa: E402
import path_filter  # noqa: E402
import program_size  # noqa: E402
import report  # noqa: E402
import unchanged  # noqa: E402
import verdicts  # noqa: E402

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
CACHE = os.path.join(ROOT, ".cache", "lib")
SUITES = {"examples": "examples", "targeted": "targeted", "phased": "end-to-end", "low_side": "low-side", "stm32": "STM32 end-to-end"}  # name in the reports
LONG = {"phased": [], "low_side": ["--low-side"], "stm32": []}  # the suites of phased.py, with their options (long_options)
REFERENCES = {"examples": "dev.json", "phased": "phased.json", "low_side": "low_side.json", "stm32": "stm32.json"}
JOBS_MAX = 240    # GitHub starts at most 256 machines from one list
SHARES_MAX = 18   # machines for one pull request in the end-to-end suite
DRIVERS = "simplefoc/Arduino-FOC-drivers"
DRIVER_SENSORS = {"observer": "encoders/MXLEMMING_observer", "hall_smooth": "encoders/smoothing"}  # of the end-to-end suite (phased.py)
CODE = (".h", ".hpp", ".c", ".cpp")
DRIVERS_SHARES_MAX = 4  # the same for one of the drivers library: a few of the runs only
FEW = 20  # runs of a pull request that differ from dev by a measure only: remarks up to there, a real effect above (set_aside)
MANY = 4  # a check of the library that fails on that many pull requests is not the fault of one of them
PRESENT = ("suite/program_size.py", "suite/upstream_prs.py", "suite/pr_site.py", "suite/replays.py", "suite/pr_result.py")
HARMLESS = 900001  # number of the first change of selftest/harmless.yaml, played as if it were a pull request
NO_BUILD = "does not compile"  # the group of the tests that could not run
REPLAYS, SITE = "candas-agent/Arduino-FOC-sim", "https://candas-agent.github.io/Arduino-FOC-sim"  # branch replays
PAGE_MAX = 1000000  # bytes: GitHub refuses the summary of a step above 1 MiB


# ------------------------------------------------------------------------------------------------ GitHub, files
def api(path):
    req = urllib.request.Request("https://api.github.com/" + path, headers={"Accept": "application/vnd.github+json"})
    if os.environ.get("GITHUB_TOKEN"):
        req.add_header("Authorization", "Bearer " + os.environ["GITHUB_TOKEN"])
    with urllib.request.urlopen(req, timeout=60) as r:
        return json.load(r)


def paged(path, key=None):
    out, page = [], 1
    while True:
        items = api("%s%sper_page=100&page=%d" % (path, "&" if "?" in path else "?", page))
        items = items[key] if key else items
        out += items
        if len(items) < 100:
            return out
        page += 1


def read(path, default=None):
    if not os.path.exists(path):
        return default
    with open(path) as f:
        return json.load(f)


def today():
    return datetime.datetime.now(datetime.timezone.utc).strftime("%Y-%m-%d")


def write(path, data):
    os.makedirs(os.path.dirname(os.path.abspath(path)), exist_ok=True)
    with open(path, "w") as f:
        if isinstance(data, str):
            f.write(data)
        else:
            json.dump(data, f, indent=1, sort_keys=True)


def reference(name):
    return read(os.path.join(ROOT, "tests", "reference", name))


# ------------------------------------------------------------------------------------------------ plan
def suites_for(files, phased):
    """The suites a list of changed files can change."""
    rel = path_filter.relevant(files)
    if any(f.startswith("src/") for f in rel):
        return ["examples", "targeted"] + (["phased"] + (["low_side"] if path_filter.current(files) else []) if phased else []) + \
            (["stm32"] if boards_for(files) else [])
    # only examples of the library: the other suites have their own sketches
    return (["examples"] if rel else []) + (["targeted"] if path_filter.stm32(files) + path_filter.avr(files) + path_filter.esp32(files) + path_filter.utils(files) else []) + \
        (["stm32"] if boards_for(files) else [])


def boards_for(files):
    """The simulated STM32 of the end-to-end runs (phased.py --stm32), "" if none: those of the families that change."""
    return ",".join(path_filter.stm32_boards(files))


def long_options(p, s):
    """The options of phased.py for one of the LONG suites of a pull request."""
    return LONG[s] + (["--stm32", p["boards"]] if s == "stm32" else [])


def of_drivers(repo):
    """The drivers library, or a fork of it."""
    return repo.endswith("-drivers")


def repo_of(p):
    """The repository of a pull request."""
    m = re.match(r"https://github\.com/([^/]+/[^/]+)/", p.get("url", ""))
    return m.group(1) if m else library.DEFAULT_REPO


def known_as(p):
    """Its name in pr-causes.yaml, known-bugs.yaml and state.json: 573, or drivers#109."""
    return "drivers#%d" % p["pr"] if of_drivers(repo_of(p)) else p["pr"]


@functools.lru_cache(None)
def driver_tests():
    """{suite: {folder of the drivers library: globs of the tests that compile it}}, from the files of the tests."""
    def load(name):
        with open(os.path.join(ROOT, "tests", name + ".yaml"), encoding="utf-8") as f:
            return yaml.safe_load(f)
    out = {s: {} for s in SUITES}
    for name in ("examples", "calibration", "features"):
        for ex, x in (load(name).get("examples") or {}).items():
            for d in x.get("drivers", []):
                out["examples"].setdefault(d, []).extend([ex + "/*", "fuzz/%s/*" % ex])
    for family, x in load("targeted")["families"].items():
        for d in x.get("drivers", []):
            out["targeted"].setdefault(d, []).append(family + "/*")
    for sensor, d in DRIVER_SENSORS.items():
        out["phased"][d] = out["low_side"][d] = ["*/*-%s-*" % sensor]
    return out


def driver_filters(files, phased):
    """{suite: filter} for a list of changed files of the drivers library: the tests that compile one of them."""
    out = {}
    for s, folders in driver_tests().items():
        globs = [g for d, gs in folders.items() if any(f.startswith("src/%s/" % d) and f.endswith(CODE) for f in files) for g in gs]
        if globs and (phased or s not in LONG):
            out[s] = ",".join(dict.fromkeys(globs))
    return out


def checks_of(repo, sha):
    """The library's own checks on GitHub (it compiles for each family of boards): {"n": how many ended, "fail": names},
    None if unknown."""
    if not os.environ.get("GITHUB_TOKEN"):
        return None
    try:
        done = [(c["name"], c["conclusion"]) for c in paged("repos/%s/commits/%s/check-runs" % (repo, sha), "check_runs")
                if c["status"] == "completed" and c["conclusion"] not in ("skipped", "neutral", "cancelled", "action_required")]
    except urllib.error.URLError:
        return None
    return {"n": len(done), "fail": sorted({n for n, c in done if c != "success"})}


def checks_text(c, others):
    """The checks in one cell. others: those that fail on dev, or on many pull requests (a board package that changed
    since): not the fault of this one."""
    if c is None:
        return "?"
    if not c["n"]:
        return "none"
    own = [n for n in c["fail"] if n not in others]
    if own:
        return "**%d of %d fail**: %s" % (len(own), c["n"], ", ".join(own[:3]) + (", ..." if len(own) > 3 else ""))
    return "pass" if not c["fail"] else "%d fail, but not only here: %s" % (len(c["fail"]), ", ".join(c["fail"][:3]))


@functools.lru_cache(None)
def notes():
    """docs/pr-causes.yaml: the causes that were looked for, and the checks that fail whatever the pull request."""
    with open(os.path.join(ROOT, "docs", "pr-causes.yaml"), encoding="utf-8") as f:
        return yaml.safe_load(f)


def cause(p):
    """The likely cause of what this pull request breaks, None if nobody looked at this commit."""
    c = (notes()["causes"] or {}).get(known_as(p))
    return c if c and p.get("head") and p["head"][:10] == c["head"][:10] else None


@functools.lru_cache(None)
def replays():
    """{pull request: page} where the tests of a pull request are played again, dev beside it (branch replays)."""
    try:
        there = api("repos/%s/contents/pr?ref=replays" % REPLAYS)
    except (urllib.error.URLError, OSError):
        return {}
    return {int(x["name"]): "%s/pr/%s/" % (SITE, x["name"]) for x in there if x["name"].isdigit()}


def tests_id():
    """Identifies the tests: a new version of them makes the old results useless. The files that only present
    them do not count."""
    r = subprocess.run(["git", "ls-tree", "-r", "HEAD", "suite", "sim", "sketches", "tests"], cwd=ROOT, capture_output=True, text=True)
    return hashlib.sha1("\n".join(x for x in r.stdout.splitlines() if not x.endswith(PRESENT) and "\tsketches/size/" not in x).encode()).hexdigest()


def examine(repo, pr, dev, phased, checks=True, main_lib=None):
    """What is known of a pull request before playing it. main_lib: the main library to play one of the drivers library with."""
    n, head = pr["number"], pr["head"]["sha"]
    p = {"pr": n, "title": pr["title"], "author": pr["user"]["login"], "draft": bool(pr.get("draft")), "head": head,
         "url": "https://github.com/%s/pull/%d" % (repo, n), "conflicts": [], "checks": checks_of(repo, head) if checks else None}
    try:
        m = library.merge(repo, dev, "pull/%d" % n, CACHE, ignore=library.not_compiled)
        p["merge"], p["conflicts"] = "partial" if m["conflicts"] else "clean", m["conflicts"]
        p["head"] = m["head"]
    except library.Conflict as e:
        p["merge"], p["conflicts"], p["head"] = "conflict", e.files, e.head
    p["files"] = library.changed(repo, dev, p["head"], CACHE)
    p["lib"] = "%s@%s+%s" % (repo, dev, p["head"])
    if main_lib:
        p.update(drivers=p["lib"], lib=main_lib, filter=driver_filters(p["files"], phased))
        p["suites"] = list(p["filter"])
    else:
        p["suites"], p["boards"] = suites_for(p["files"], phased), boards_for(p["files"])
    return p


def harmless(args, dev):
    """The changes of selftest/harmless.yaml as pull requests: a test that one of them fails is a false alarm. --prs harmless: all of
    them; harmless/<name>,harmless/<name>: these."""
    wanted, out = re.findall(r"harmless/(\w+)", args.prs), []
    for k, (name, c) in enumerate(library.harmless().items()):
        if wanted and name not in wanted:
            continue
        files = [c["file"]]
        out.append({"pr": HARMLESS + k, "title": "%s: %s" % (name, c["about"]), "author": "the simulator", "draft": False, "head": dev,
                    "url": "https://github.com/%s/blob/dev/selftest/harmless.yaml" % REPLAYS, "conflicts": [], "checks": None, "merge": "clean",
                    "files": files, "lib": "%s@%s+harmless/%s" % (args.repo, dev, name), "suites": suites_for(files, args.phased),
                    "boards": boards_for(files)})
    return out


def plan(args):
    """Writes plan.json: every pull request, and what each machine has to play."""
    dev = library.resolve("%s@dev" % args.repo, CACHE)["sha"]
    fake = harmless(args, dev) if args.prs.startswith("harmless") else []
    prs = [] if fake else sorted(paged("repos/%s/pulls?state=open" % args.repo), key=lambda p: -p["number"])
    if args.prs != "open" and not fake:
        wanted = {int(x) for x in re.findall(r"\d+", args.prs)}
        missing = wanted - {p["number"] for p in prs}
        prs = [p for p in prs if p["number"] in wanted] + [api("repos/%s/pulls/%d" % (args.repo, n)) for n in sorted(missing)]
    state, tests = read(args.state, {}), tests_id()
    main_lib = "%s@%s" % (library.DEFAULT_REPO, reference("dev.json")["library"]["sha"]) if of_drivers(args.repo) else None
    todo = []
    for pr in fake or prs:
        p = pr if fake else examine(args.repo, pr, dev, args.phased, not args.no_checks, main_lib)
        p["key"] = hashlib.sha1(("%s|%s|%s" % (p["lib"] + p.get("drivers", ""), tests, p["suites"])).encode()).hexdigest()
        old = state.get(str(known_as(p)))
        if old and old["key"] == p["key"] and not args.again:
            p["kept"] = old
        todo.append(p)
        print("#%d %s: %s, %s" % (p["pr"], p["title"], p["merge"], "already tested" if "kept" in p else
                                  ", ".join(p["suites"]) or "nothing to play"), flush=True)
    count = {}
    for p in todo:
        for name in (p["checks"] or {}).get("fail", []):
            count[name] = count.get(name, 0) + 1
    others = set(notes()["known_checks"]) | set(({} if args.no_checks else checks_of(args.repo, dev) or {}).get("fail", [])) | {n for n, k in count.items() if k >= MANY}
    for p in todo:
        p["checks"] = checks_text(p["checks"], others)
        print("#%d, the library's own checks: %s" % (p["pr"], p["checks"]))
    refs = {(reference(f)["library"]["drivers"] if main_lib else reference(f)["library"])["sha"] for f in REFERENCES.values()}
    play = [p for p in todo if p["suites"] and p["merge"] != "conflict" and "kept" not in p]
    base = ["examples"] + (["phased", "low_side"] if args.phased else [])  # the suites with a stored reference
    base = [s for s in base if any(s in p["suites"] for p in play)] if main_lib else base
    base += ["stm32"] if any("stm32" in p["suites"] for p in play) else []
    if play and base and refs != {dev}:  # dev moved since the reference was stored: its own differences are not theirs
        p = {"pr": 0, "title": "dev itself", "author": "", "draft": False, "head": dev, "merge": "clean", "conflicts": [],
             "files": [], "checks": "?", "url": "https://github.com/%s/tree/dev" % args.repo, "key": "",
             "suites": base, "lib": "%s@%s" % (args.repo, dev),
             "boards": ",".join(sorted({b for x in play for b in x.get("boards", "").split(",") if b}))}
        if main_lib:  # every test that one of the pull requests plays
            p.update(drivers=p["lib"], lib=main_lib, filter={s: ",".join(dict.fromkeys(
                g for x in play if s in x["suites"] for g in x["filter"][s].split(","))) for s in base})
        todo.insert(0, p)
        play.insert(0, p)
    if not main_lib and not args.play_same:
        same_programs(args, dev, [p for p in play if p["pr"]])
    if not main_lib and not args.no_size:
        measure_sizes(args, dev, [p for p in todo if p["pr"] and p["merge"] != "conflict" and any(f.startswith("src/") for f in p["files"])])
    long = {}
    for s in LONG:
        todo_long, machines, long[s] = [p for p in play if s in p["suites"]], {}, []
        most = DRIVERS_SHARES_MAX if main_lib else SHARES_MAX
        for p in todo_long:
            tests, same, options = filter_of(p, s), same_file(args, p, s), long_options(p, s)
            if s == "stm32":  # one machine for each list of runs
                most = len(p["boards"].split(","))
            key = (tests, same, *options)
            if key not in machines:
                f = os.path.join(args.out, "shares.json")
                subprocess.run([sys.executable, os.path.join(ROOT, "suite", "phased.py"), "--lib", p["lib"], "--filter", tests, "--plan",
                                str(max(1, min(most, JOBS_MAX // len(todo_long)))), "--plan-out", f] + options + with_same(same), check=True)
                machines[key] = read(f)["machines"]
            long[s] += [{"suite": s, "name": "%d-%d" % (p["pr"], k), "lib": p["lib"], "filter": tests, "pairs": m, **with_drivers(p),
                         **({"same": os.path.basename(same)} if same else {}), **({"boards": p["boards"]} if s == "stm32" else {})}
                        for k, m in enumerate(machines[key])]
    write(os.path.join(args.out, "plan.json"), {
        "repo": args.repo, "dev": dev, "all": args.prs == "open", "prs": todo,
        # shares of .github/workflows/arm-shares.yml
        "tests": [{"suite": "examples", "name": str(p["pr"]), "lib": p["lib"], "series": "full", "filter": filter_of(p, "examples"), **with_drivers(p),
                   **({"same": os.path.basename(same_file(args, p, "examples"))} if same_file(args, p, "examples") else {})}
                  for p in play if "examples" in p["suites"]],
        "targeted": [{"suite": "targeted", "name": str(p["pr"]), "lib": p["lib"], "against": p["lib"].split("+")[0],
                      "filter": filter_of(p, "targeted"), **with_drivers(p)} for p in play if "targeted" in p["suites"]],
        **long,
        "reports": [p["pr"] for p in todo if "kept" not in p]})


def same_programs(args, dev, prs):
    """Finds, for each pull request, the programs that are the same as with dev, byte for byte: their tests are not played
    (suite/unchanged.py). Writes same-<N>.json."""
    def built(spec, suites):
        return unchanged.programs(library.resolve(spec, CACHE)["path"], suites, args.out, args.build, os.path.dirname(CACHE))
    suites = [s for s in unchanged.SUITES if any(s in p["suites"] for p in prs)]
    base = built("%s@%s" % (args.repo, dev), suites) if suites else {}
    if suites and not base:
        print("the programs cannot be compared with those of dev here: every test is played")
    for p in prs if base else []:
        p["same"] = unchanged.common(built(p["lib"], [s for s in p["suites"] if s in base]), base)
        write(os.path.join(args.out, "same-%d.json" % p["pr"]), p["same"])
        print("#%d, programs that are the same as with dev: %s" % (p["pr"], ", ".join(
            "%s %d of %d" % (SUITES[s], len(x), len(base[s])) for s, x in p["same"].items()) or "unknown"), flush=True)


def measure_sizes(args, dev, prs):
    """The size of a few programs with each pull request, against dev (suite/program_size.py): p["size"]. The kept ones too: it takes seconds."""
    def measured(spec):
        return program_size.measure(library.resolve(spec, CACHE)["path"])
    old = measured("%s@%s" % (args.repo, dev)) if prs else None
    for p in prs:
        new = measured(p["lib"])
        p["size"] = {"new": new, "old": old, "verdict": program_size.verdict(new, old)}
        print("#%d, size of the programs: %s" % (p["pr"], "; ".join(program_size.say(p["size"]["verdict"]))), flush=True)


def same_file(args, p, suite):
    """The list of its programs that are the same as with dev, None if there is none in this suite."""
    return os.path.join(args.out, "same-%d.json" % p["pr"]) if (p.get("same") or {}).get(suite) else None


def with_same(path):
    return ["--same", path] if path else []


# ------------------------------------------------------------------------------------------------ playing one
def folder(args, n):
    return os.path.join(args.out, "pr-%d" % n)


def with_drivers(p):
    """The part of a share that names the drivers library, when it is the one that changes."""
    return {"drivers": p["drivers"], "against_drivers": p["drivers"].split("+")[0]} if "drivers" in p else {}


def filter_of(p, suite):
    """The tests of a suite that a pull request can change."""
    if "filter" in p:
        return p["filter"][suite]
    if suite != "targeted":
        return "*"
    if any(f.startswith("src/") for f in path_filter.relevant(p["files"])):
        return "*"
    return ",".join((["stm32_*"] if path_filter.stm32(p["files"]) else []) + (["avr_*"] if path_filter.avr(p["files"]) else []) +
                    (["esp32_*"] if path_filter.esp32(p["files"]) else []) + (["utility_examples/*"] if path_filter.utils(p["files"]) else []))


def test(args, p):
    """The examples suite and the targeted tests of one pull request."""
    d = folder(args, p["pr"])
    drivers = ["--drivers", p["drivers"]] if "drivers" in p else []
    cmds = []
    if "examples" in p["suites"]:
        cmds.append(["run_suite.py", "--lib", p["lib"], "--series", "full", "--plots", "fail", "--out", os.path.join(d, "examples"),
                     "--filter", filter_of(p, "examples")] + drivers + with_same(same_file(args, p, "examples")))
    if "targeted" in p["suites"]:
        cmds.append(["targeted.py", "--lib", p["lib"], "--against", p["lib"].split("+")[0], "--out", os.path.join(d, "targeted"),
                     "--filter", filter_of(p, "targeted")] + drivers + (["--against-drivers", with_drivers(p)["against_drivers"]] if drivers else []))
    for c in cmds:
        print("+ " + " ".join(c), flush=True)
        subprocess.run([sys.executable, os.path.join(ROOT, "suite", c[0])] + c[1:])  # what it found is in its files


# ------------------------------------------------------------------------------------------------ results of one
def same_numbers(a, b):
    """The same measures; the last digits can differ between processors (sine of the simulated motor)."""
    if isinstance(a, dict) and isinstance(b, dict):
        return a.keys() == b.keys() and all(same_numbers(a[k], b[k]) for k in a)
    if isinstance(a, float) and isinstance(b, float):
        return a == b or math.isclose(a, b, rel_tol=1e-9, abs_tol=1e-12) or a != a and b != b
    return a == b


def not_as_on_a_pc():
    """The groups of examples with a bug that only shows on ARM: their numbers are never those of the reference."""
    with open(os.path.join(ROOT, "tests", "scenarios.yaml")) as f:
        return {k["match"].split("/")[0] for k in yaml.safe_load(f)["known_bugs"] if k.get("processor") == "arm"}


def by_chance(ref):
    """dev fails this scenario only on checks that it passes when it is a little varied: one more pass says nothing."""
    return bool(ref.get("_failed")) and set(ref["_failed"]) <= set(ref.get("_unstable") or ())


def result_examples(d, dev=None):
    """dev: the folder of dev itself, played in the same run because it is newer than the stored reference."""
    res, ref = read(os.path.join(d, "examples", "results.json")), reference("dev.json")["scenarios"]
    live = read(os.path.join(dev, "examples", "results.json")) if dev else None
    if not res:
        return None
    r = {"n": len(res["verdicts"]), "same": sum(bool(v.get("same")) for v in res["verdicts"].values()), "breaks": {}, "fixes": {}, "changed": 0, "compared": 0,
         "errors": sorted({e["line"] for e in (res["meta"]["library"].get("build_errors") or {}).values()})}
    skip = not_as_on_a_pc() if "stm32" in res["meta"].get("build", "") else set()
    for sid, v in res["verdicts"].items():
        was, group = ref.get(sid) or {}, sid.split("/")[0]
        if v.get("no_build") and v["status"] == "fail":
            group = NO_BUILD
            r["errors"] = sorted(set(r["errors"]) | {v["checks"][0]["detail"]})
        if v["status"] == "fail":
            r["breaks"][sid] = {"group": group, "why": report.short_reason(v), **({"measure": True} if report.only_measures(v) else {})}
        elif v.get("better"):  # dev fails it now and then, this change clearly less often
            r["fixes"][sid] = {"group": group, "why": v["note"]}
        elif v["status"] == "pass" and (was.get("_status", "pass") != "pass" and not by_chance(was)
                                        or group in skip and v.get("note")):  # a known bug of ARM is gone
            r["fixes"][sid] = {"group": group, "why": "failed on dev"}
        if group in skip:
            continue
        r["compared"] += 1
        if v.get("same"):  # not played: the same program as dev
            continue
        now = {k: x["values"] for k, x in res["results"][sid]["measures"].items()}
        was = {k: x["values"] for k, x in live["results"][sid]["measures"].items()} if live and sid in live["results"] else \
            {k: x for k, x in was.items() if not k.startswith("_")}
        r["changed"] += bool(v.get("no_build")) or not same_numbers(now, was)
    return r


def result_targeted(d, dev=None):
    res = read(os.path.join(d, "targeted", "results.json"))
    if not res:  # no case ran: the report has the compiler error, or the machine stopped
        page = os.path.join(d, "targeted", "report.md")
        text = open(page).read() if os.path.exists(page) else ""
        if "Does not compile: no case was run" not in text:
            return None
        return {"n": 0, "breaks": {}, "fixes": {}, "errors": [build.build_error(text.split("```")[1], "")["line"]]}
    with open(os.path.join(ROOT, "tests", "targeted.yaml")) as f:
        titles = {k: x.get("title", k) for k, x in yaml.safe_load(f)["families"].items()}
    r = {"n": len(res["cases"]), "breaks": {}, "differs": {}, "fixes": {}, "errors": []}
    for c in res["cases"]:
        if c["status"] == "fail":
            new = c.get("broken") or []  # in a group of independent checks, one that dev passes
            why = next("%s: %s" % (name, detail) for ok, name, detail in c["checks"] if not ok and (not new or name in new))
            built = not why.startswith("compiles: ")
            kind = "differs" if c.get("dev_failed") and not new else "breaks"  # a test that dev fails too, on another check
            if kind == "differs":
                why += " (dev: %s)" % ", ".join(c["dev_failed"][:2])
            r[kind][c["id"]] = {"group": titles[c["id"].split("/")[0]] if built else NO_BUILD, "why": why[:200]}
        elif c["status"] == "fixed":
            r["fixes"][c["id"]] = {"group": titles[c["id"].split("/")[0]], "why": c["known"]}
        elif c["status"] == "known bug" and c.get("repaired"):  # several bugs in one case, some of them fixed
            r["fixes"][c["id"]] = {"group": titles[c["id"].split("/")[0]], "why": ("a part of it: " + ", ".join(c["repaired"]))[:200]}
    return r


def result_phased(d, dev=None, suite="phased"):
    res, ref = read(os.path.join(d, suite, "summary.json")), reference(REFERENCES[suite])["scenarios"]
    if not res:
        return None
    runs = {i: v for i, v in res.items() if "~from" not in i}  # a continuation is the same run, played further
    if any(v["phases"] and set(v["phases"].values()) == {"not played"} for v in runs.values()):
        return None  # a machine stopped before the end (split.load_parts): no result, rather than failures that are not
    r = {"n": len(runs), "same": sum(bool(v.get("same")) for v in runs.values()), "breaks": {}, "differs": {}, "fixes": {}, "errors": []}
    for i, v in runs.items():
        sensor, was = i.split("/")[1].split("-")[1], (ref.get(i) or {}).get("_status", "pass")
        if v["status"] == "fail":
            at = v.get("stopped_by") or v.get("first_fail") or "run"
            if at == "prologue":
                at = "start-up, " + next((k for k, x in (v.get("init") or {}).items() if x == "fail"), "init")
            at = re.sub(r"^\d ", "", at)
            built = "no build" not in v["phases"].values()
            # on dev nothing worked after the start-up either: this change only fails sooner
            before = [x for k, x in ((ref.get(i) or {}).get("_phases") or {}).items() if k != "prologue"]
            kind = "differs" if was != "pass" and before and "pass" not in before else "breaks"
            r[kind][i] = {"group": "%s (%s)" % (at, sensor) if built else NO_BUILD,
                          "why": (v.get("why") or "fails in: " + at)[:200] if built else "",
                          **({"measure": True} if v.get("only_measures") else {})}
        elif v["status"] == "fixed" or v["status"] == "pass" and was != "pass":
            r["fixes"][i] = {"group": sensor, "why": "failed on dev"}
        elif v["status"] in ("known bug", "dev fails too") and v.get("repaired"):  # another phase still fails
            r["fixes"][i] = {"group": sensor, "why": "a part of it: " + ", ".join(re.sub(r"^\d ", "", p).replace("prologue", "start-up") for p in v["repaired"])}
    return r


RESULTS = {"examples": result_examples, "targeted": result_targeted, "phased": result_phased,
           "low_side": functools.partial(result_phased, suite="low_side"), "stm32": functools.partial(result_phased, suite="stm32")}


def without_dev(res, base):
    """Removes what dev itself breaks or fixes (only when dev is newer than the stored reference)."""
    for kind in [k for k in ("breaks", "differs", "fixes") if k in res]:
        res[kind] = {i: x for i, x in res[kind].items() if i not in (base or {}).get(kind, {})}
    return res


def set_aside(res):
    """A few runs whose measures alone moved away from those of dev, each limit of their own held, are remarks: they do not
    break anything. A change of a few microseconds does that. More than FEW in all the suites together: the change does
    act on the control, they stay with what breaks (docs/false-alarms.md)."""
    moved = [(s, i) for s, r in res.items() if r for i, x in r["breaks"].items() if x.get("measure")]
    for s, i in moved if len(moved) <= FEW else ():
        res[s].setdefault("remarks", {})[i] = res[s]["breaks"].pop(i)
    return res


def verdict(p, res):
    """breaks, differs, fixes, same, not testable, conflict or error."""
    if p["merge"] == "conflict":
        return "conflict"
    if not p["suites"]:
        return "not testable"
    if any(res.get(s) is None for s in p["suites"]):
        return "error"
    if test_only(res):
        return "not testable"
    return "breaks" if any(r["breaks"] or r["errors"] for r in res.values()) else \
        "fixes" if any(r["fixes"] for r in res.values()) else "differs" if any(r.get("differs") for r in res.values()) else "same"


def test_only(res):
    """Nothing could be played because a test sketch does not compile with the change: it says nothing on the change."""
    return bool(res) and all(r and not r["n"] and r["errors"] and all(e.startswith("sketches/") for e in r["errors"]) for r in res.values())


def grouped(items):
    """[(group, number, first example, why)], the largest group first."""
    g = {}
    for i, x in items.items():
        g.setdefault(x["group"], []).append((i, x["why"]))
    return sorted(((k, len(v), v[0][0], v[0][1]) for k, v in g.items()), key=lambda x: (-x[1], x[0]))


def cell(s):
    return " ".join(str(s).replace("|", "/").replace("<", "&lt;").split())


def page(path):
    """A file of this repository on GitHub, at the version of the tests that ran."""
    return report.sources() + path


ABOUT = {"examples": "docs/tests/README.md", "targeted": "docs/targeted.md", "phased": "docs/phased.md",
         "low_side": "docs/tests/low_side.md", "stm32": "docs/tests/stm32_end_to_end.md"}  # what a suite plays


def suite_link(s):
    return "[%s](%s)" % (SUITES[s], page(ABOUT[s]))


@functools.lru_cache(None)
def described(s, group):
    """Where a group of tests of the report is explained in simple words: a page of its own (a phone does not go to
    a place inside a page), None if nowhere."""
    if group == NO_BUILD:
        return None
    step = s in LONG and re.match(r"(start-up, )?(\w[\w-]*) \(", group)  # what is fixed has the sensor only
    if step:  # the step that fails
        name = "step_%s.md" % (step.group(2) if not step.group(1) or step.group(2) == "current" else "sensor")
        return "docs/tests/" + name if os.path.exists(os.path.join(ROOT, "docs", "tests", name)) else None
    with open(os.path.join(ROOT, "docs", "tests", "README.md"), encoding="utf-8") as f:
        name = re.search(r"\[%s\]\((\w+\.md)\)" % re.escape(group), f.read())
    return "docs/tests/" + name.group(1) if name else None


def tests_link(s, group):
    """Name of a group of tests, linked to what it plays."""
    where = described(s, group)
    return "[%s](%s)" % (cell(group), page(where)) if where else cell(group)


def compiles(p, errors, only_a_test, played):
    """Whether it compiles: in the simulator, then for the boards (the library's own checks)."""
    text = "not compiled in the simulator" if not played else "yes" if not errors else \
        "a test of the simulator does not" if only_a_test else "**no**"
    return text if p["checks"] in ("?", "none") else "%s; boards: %s" % (text, cell(p["checks"]))


def overview(p, dev, res):
    """First page of the report of one pull request."""
    L = ["# [#%d](%s) %s" % (p["pr"], p["url"], cell(p["title"])), "",
         "By %s%s. Commit `%s`, tested on %s." % (p["author"] or "simplefoc", ", draft" if p["draft"] else "", p["head"][:10], today()), "",
         "- Merges into dev `%s`: %s" % (
             dev[:10],
             {"clean": "yes", "partial": "yes, except files the simulator does not compile (%s)" % ", ".join(p["conflicts"]),
              "conflict": "**no**, conflict in " + ", ".join(p["conflicts"])}[p["merge"]]),
         "- Compiles: %s" % (compiles(
             p, [e for r in res.values() if r for e in r["errors"]], test_only(res), any(res.values()))), ""]
    if "drivers" in p:
        L.insert(-1, "- Played with the main library, dev `%s`; only the tests that use what it changes" % p["lib"].split("@")[1][:10])
    if not res:
        L += ["Not played: %s." % ("it has to be merged with dev first" if p["merge"] == "conflict" else
                                   "the simulator does not compile the files it changes"), ""]
    else:
        L += ["| Suite | Played | Breaks | Fixes |", "|---|---|---|---|"]
    for s in res:
        r = res.get(s)
        L.append("| %s | %s |" % (suite_link(s), "%d | %d | %d" % (r["n"], len(r["breaks"]), len(r["fixes"])) if r else
                                  "no result: did not run to the end | |"))
    L.append("")
    same, total = (sum(r.get(k, 0) for r in res.values() if r and "same" in r) for k in ("same", "n"))
    if same:
        L += [unchanged.line(same, total), ""]
    errors = sorted({e for r in res.values() if r for e in r["errors"]})
    if errors:
        L += ["## A test of the simulator does not compile with it: not played"
              if test_only(res) else "## Does not compile", ""] + ["- %s" % report.code(e) for e in errors] + [""]
    ex = res.get("examples")
    if ex:
        L += ["%d of the %d simulations of the examples compared give the same numbers as dev." % (ex["compared"] - ex["changed"], ex["compared"]), ""]
    low, inline = ((res.get(s) or {}).get("breaks") for s in ("low_side", "phased"))
    if low and inline is not None:
        L += ["%d of the %d low-side runs that break do not break with the inline sense of the end-to-end suite." % (
            len(set(low) - set(inline)), len(low)), ""]
    for kind, title in () if not res else (("breaks", BREAKS[3:]), ("fixes", "What fails on dev and passes with this change"),
                        ("differs", "What fails on dev too, in another way"), ("remarks", REMARKS)):
        rows = [(s, g) for s in p["suites"] if res.get(s) for g in grouped(res[s].get(kind, {}))]
        if not rows and kind in ("differs", "remarks"):
            continue
        L += ["## " + title, ""]
        if kind == "remarks":
            L += ["Not counted as broken: in these few runs a measure moved away from the one of dev, and every limit is held. A "
                  "change of a few microseconds is enough for that ([false alarms](%s))." % page("docs/false-alarms.md"), ""]
        if not rows:
            L += ["Nothing.", ""]
            continue
        L += ["| Suite | Tests | %s | Why |" % ("Fixed tests | Fixed test" if kind == "fixes" else "Runs | First one" if kind == "remarks" else "Failed tests | Failing test"), "|---|---|---|---|---|"]
        L += ["| %s | %s | %d | `%s` | %s |" % (SUITES[s], tests_link(s, g), n, i, cell(why)) for s, (g, n, i, why) in rows] + [""]
    if p.get("size"):
        z = p["size"]
        L += ["## Size of the programs", "", "Flash compared with dev: **%s**. [What is compiled](%s)." % ("; ".join(program_size.say(z["verdict"])), page("docs/size.md")), ""]
        L += program_size.table(z["new"], z["old"]) + ["", program_size.note(), ""]
    L += ["## Files changed", ""] + ["- `%s`" % f for f in p["files"][:40]]
    if len(p["files"]) > 40:
        L.append("- ... %d more" % (len(p["files"]) - 40))
    if res:
        L += ["", "Played again on a computer: `python3 suite/upstream_prs.py%s --prs %d%s`" % (
            "" if home(p) else " --repo " + p.get("drivers", p["lib"]).split("@")[0], p["pr"], " --phased" if "phased" in p["suites"] else "")]
    return "\n".join(L + [""])


REMARKS = "Remarks: what differs a little from dev"
BREAKS = "## What passes on dev and fails with this change"


def with_notes(text, p, links):
    """The report with what does not come from the tests of this run: the replay and the likely cause, the cause apart
    from the results and said to be written by an AI."""
    if p["pr"] in links:
        text = re.sub(r"^By .*$", lambda m: "%s\n\n▶ [Watch the replay](%s): some of these tests, dev and this change side by side." % (
            m.group(0), links[p["pr"]]), text, count=1, flags=re.M)
    c = cause(p)
    if c:
        part = "\n\n".join(["## Likely cause", "*Written by an AI (Claude) after reading the code. Not a result of the simulator.*",
                            *c["text"], "Checked: " + c["checked"]])
        text = text.replace(BREAKS, part + "\n\n" + BREAKS, 1) if BREAKS in text else text + "\n" + part + "\n"
    return text


def home(p):
    """A pull request of the library itself, not of a fork nor of the drivers library."""
    return p.get("drivers", p.get("lib", library.DEFAULT_REPO)).split("@")[0] == library.DEFAULT_REPO


def short(p, res):
    """The result in a few numbers, for the comment in the pull request (pr_result.py): {"verdict", "suites": {suite: {"n",
    "breaks" and "fixes": {group: number of tests}}}, "errors": number of compiler errors, "size": program_size.verdict or None}."""
    return {"verdict": verdict(p, res), "size": (p.get("size") or {}).get("verdict"), "errors": len({e for r in res.values() if r for e in r["errors"]}), "suites": {
        s: {"n": r["n"], **{k: {g[0]: g[1] for g in grouped(r[k])} for k in ("breaks", "fixes")}} for s, r in res.items() if r}}


def merge_parts(args, p, d):
    """One report of each suite of phased.py from the shares of the machines."""
    for s in LONG:
        parts = os.path.join(d, "parts", s)
        same = same_file(args, p, s)
        if s in p["suites"] and (same or glob.glob(os.path.join(parts, "**", "*.json"), recursive=True)):
            subprocess.run([sys.executable, os.path.join(ROOT, "suite", "phased.py"), "--merge", parts, "--out", os.path.join(d, s),
                            "--filter", filter_of(p, s), "--lib", p["lib"]] + long_options(p, s) + with_same(same))


def make_report(args, p, dev):
    """overview.md, one page per suite (cut to what GitHub accepts) and result.json."""
    d = folder(args, p["pr"])
    merge_parts(args, p, d)
    # dev itself was played: what it breaks since the stored reference is not the fault of the pull request
    here = read(os.path.join(args.out, "plan.json"))["prs"] if p["pr"] else []
    base = next((x for x in here if x["pr"] == 0), None)
    dev_dir = folder(args, 0) if base else None
    if base:
        merge_parts(args, base, dev_dir)
    res = {s: RESULTS[s](d, dev_dir) for s in p["suites"]} if p["merge"] != "conflict" else {}
    if base:
        res = {s: without_dev(r, RESULTS[s](dev_dir) if s in base["suites"] else None) if r else r for s, r in res.items()}
    res = set_aside(res)
    text = overview(p, dev, res)
    write(os.path.join(d, "overview.md"), text)
    write(os.path.join(d, "result.json"), res)
    write(os.path.join(d, "short.json"), short(p, res))
    if home(p) or p.get("drivers", "").startswith(DRIVERS + "@"):  # not for a fork; the replays are those of the main library
        text = with_notes(text, p, replays() if home(p) else {})
    print(text)
    os.makedirs(os.path.join(d, "pages"), exist_ok=True)
    write(os.path.join(d, "pages", "overview.md"), text)
    for s in p["suites"]:
        src = os.path.join(d, s, "report.md")
        if os.path.exists(src):
            with open(src, "rb") as f:
                page = f.read()
            if len(page) > PAGE_MAX:
                page = page[:PAGE_MAX].decode("utf-8", "ignore").encode() + b"\n\nCut here: the whole report is in the artifact of this run.\n"
            with open(os.path.join(d, "pages", s + ".md"), "wb") as f:
                f.write(page)


# ------------------------------------------------------------------------------------------------ the table
RESULT = {"breaks": "❌ breaks", "fixes": "✅ fixes", "differs": "🔸 fails differently", "same": "✅ same as dev", "not testable": "➖ not testable here",
          "conflict": "⚠️ conflict", "error": "⚠️ no result"}


def report_links():
    """{pull request: page of its report} for the machines "Report #N" of this GitHub run."""
    run, repo = os.environ.get("GITHUB_RUN_ID"), os.environ.get("GITHUB_REPOSITORY")
    if not run or not repo:
        return {}
    jobs = paged("repos/%s/actions/runs/%s/jobs?filter=latest" % (repo, run), "jobs")
    names = [(re.fullmatch(r"Report #(\d+)", j["name"]), j["id"]) for j in jobs]
    return {int(m.group(1)): "%s/%s/actions/runs/%s#summary-%d" % (
        os.environ.get("GITHUB_SERVER_URL", "https://github.com"), repo, run, i) for m, i in names if m}


def numbers(res, kind):
    """How many tests, for each suite: the list of them is in the report of the pull request."""
    count = [(len((res.get(s) or {}).get(kind, {})), name) for s, name in SUITES.items()]
    return "<br>".join("%d %s" % (n, name[:-1] if name == "examples" and n == 1 else name) for n, name in count if n)


def position(r):
    """Order of the table: dev, what breaks first, then the newest."""
    return r["pr"] != 0, list(RESULT).index(r["verdict"]), -r["pr"]


def narrow(title):
    """Lets a phone cut the long names of a title (limit_voltage_vector, tuneCurrentController): the table fits its screen.
    Zero-width spaces: GitHub removes <wbr>."""
    return re.sub(r"(?<=[a-z]{2})(?=[A-Z(])|(?<=_)(?=[A-Za-z]{2})", "\u200b", title)


def table_text(repo, dev, rows, links=None):
    """The table: one short line for each pull request. rows: [(pull request, result)], in order; links: replays()."""
    count = [r["verdict"] for p, r in rows if p["pr"]]
    L = ["# Open pull requests of %s" % repo, "",
         "%d pull requests, each merged into dev `%s` and compared with it on the simulator: %s." % (
             len(count), dev[:10], ", ".join("%d %s" % (count.count(v), t) for v, t in RESULT.items() if v in count)), "",
         "*Breaks*: tests that pass on dev and fail with the change; *fixes*: the opposite. One cause can fail hundreds of tests. "
         "Click a result for the details, the name of a suite for its tests.", ""]
    if of_drivers(repo):
        L += ["The simulator has tests for these folders only: %s. A change elsewhere is *not testable here*." % ", ".join(
            "`%s`" % d for d in sorted({d for folders in driver_tests().values() for d in folders})), ""]
    sized = any(r.get("size") for p, r in rows)
    if sized:
        L += ["[*Flash*](%s): bytes that a few small programs gain or lose, the smallest and the largest change." % page("docs/size.md"), ""]
    L += ["| Pull request | Result | Breaks | Fixes |%s Likely cause (written by an AI) |" % (" Flash |" if sized else ""), "|---|---|---|---|---|" + "---|" * sized]
    keys = {"example": "examples", **{v: k for k, v in SUITES.items()}}
    for p, r in rows:
        name = RESULT[r["verdict"]]
        # a result kept from an older version also lists the tests
        broken, fixed = ("<br>".join("**%s** [%s](%s)" % (n, x, page(ABOUT[keys[x]])) for n, x in re.findall(r"(\d+) (examples?|targeted|end-to-end|low-side|STM32 end-to-end)", r[k])) for k in ("breaks", "fixes"))
        if r["errors"] and not r.get("test_only"):
            broken = "**does not compile**" + ("<br>" + broken if broken else "")
        replay = "<br>[▶ replay](%s)" % links[p["pr"]] if p["pr"] in (links or {}) else ""
        size = " %s |" % "<br>".join(program_size.say(r["size"]) if r.get("size") else []) if sized else ""
        L.append("| [%s](%s) %s%s | %s | %s | %s |%s %s |" % (
            "#%d" % p["pr"] if p["pr"] else "dev", p["url"], narrow(cell(p["title"])), " (draft)" if p["draft"] else "",
            ("[%s](%s)" % (name, r["report"]) if r["report"] else name) + replay, broken, fixed, size, (cause(p) or {}).get("short", "")))
    return "\n".join(L + [""])


def make_table(args, the_plan):
    links, state, rows = report_links(), read(args.state, {}), []
    base = read(os.path.join(folder(args, 0), "result.json"), {})
    for p in the_plan["prs"]:
        n = p["pr"]
        if "kept" in p:
            row = dict(p["kept"], title=p["title"], checks=p["checks"])
        else:
            res = read(os.path.join(folder(args, n), "result.json"), {})
            res = {s: without_dev(r, base.get(s)) if r and n else r for s, r in res.items()}
            row = {"key": p["key"], "title": p["title"], "verdict": verdict(p, res), "breaks": numbers(res, "breaks"),
                   "differs": numbers(res, "differs"), "test_only": test_only(res),
                   "fixes": numbers(res, "fixes"), "date": today(), "checks": p["checks"], "merge": p["merge"],
                   "errors": sorted({e for r in res.values() if r for e in r["errors"]}),
                   "report": links.get(n) or ("pr-%d/overview.md" % n if os.path.exists(os.path.join(folder(args, n), "overview.md")) else None),
                   "played": [s for s in p["suites"] if res.get(s)]}
            if 0 < n < HARMLESS and row["verdict"] != "error":  # without a result: played again next time
                state[str(known_as(p))] = row
        # measured each time: not kept with the result
        rows.append((p, dict({k: x for k, x in row.items() if k != "size"}, **({"size": p["size"]["verdict"]} if p.get("size") else {}))))
    write(args.state, state)
    rows.sort(key=lambda x: position(dict(x[1], pr=x[0]["pr"])))
    count = [r["verdict"] for p, r in rows if p["pr"]]
    text = table_text(the_plan["repo"], the_plan["dev"], rows, {} if of_drivers(the_plan["repo"]) else replays())
    write(os.path.join(args.out, "summary.md"), text)
    write(os.path.join(args.out, "summary.json"), {"repo": the_plan["repo"], "dev": the_plan["dev"], "rows": [
        dict({k: p[k] for k in ("pr", "title", "author", "draft", "url", "head", "files", "conflicts")}, **r) for p, r in rows]})
    print(text)


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--repo", default=library.DEFAULT_REPO)
    ap.add_argument("--prs", default="open", help="open (default): all the open ones, or numbers: 123,456; harmless: the "
                    "changes of selftest/harmless.yaml, that must break nothing (docs/false-alarms.md)")
    ap.add_argument("--phased", action="store_true", help="also the end-to-end suite (about 40 min more for each on 4 cores), and "
                    "its runs that measure the current again with a low-side sense (20 min) if the change is about the current")
    ap.add_argument("--no-checks", action="store_true", help="do not read the library's own checks (they may still be running)")
    ap.add_argument("--no-size", action="store_true", help="do not measure the size of the programs on an F103 and an Uno (suite/program_size.py)")
    ap.add_argument("--again", action="store_true", help="test again what did not change since the last time")
    ap.add_argument("--play-same", action="store_true", help="play also the tests whose program is the same as with dev "
                    "(suite/unchanged.py): slower, a check that the result does not depend on it")
    ap.add_argument("--out", default=os.path.join(ROOT, "out", "prs"))
    ap.add_argument("--state", default=None, help="results kept from one time to the next (default <out>/state.json)")
    g = ap.add_mutually_exclusive_group()
    g.add_argument("--plan", action="store_true", help="only list and share the work: plan.json")
    g.add_argument("--report", type=int, metavar="N", help="only write the report of this one")
    g.add_argument("--table", action="store_true", help="only write the table")
    args = ap.parse_args()
    os.makedirs(args.out, exist_ok=True)
    args.build = "stm32" if args.plan else "computer"  # what the machines of GitHub play, or this computer
    args.state = args.state or os.path.join(args.out, "state.json")
    if args.report is None and not args.table:
        plan(args)
        if args.plan:
            return 0
    the_plan = read(os.path.join(args.out, "plan.json"))
    prs = {p["pr"]: p for p in the_plan["prs"]}
    if args.report is not None:
        make_report(args, prs[args.report], the_plan["dev"])
    else:
        for n in [] if args.table else the_plan["reports"]:
            test(args, prs[n])
            for s in [s for s in LONG if s in prs[n]["suites"]]:
                subprocess.run([sys.executable, os.path.join(ROOT, "suite", "phased.py"), "--lib", prs[n]["lib"],
                                "--out", os.path.join(folder(args, n), s), "--filter", filter_of(prs[n], s)] +
                               (["--drivers", prs[n]["drivers"]] if "drivers" in prs[n] else []) + long_options(prs[n], s) + with_same(same_file(args, prs[n], s)))
            make_report(args, prs[n], the_plan["dev"])
        make_table(args, the_plan)
    return 0


if __name__ == "__main__":
    verdicts.run(main)
