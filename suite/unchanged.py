"""Tests that a change of the library cannot change: their program is the same, byte for byte, as the one of dev. The same
program with the same settings gives the same run, so the pull request table (upstream_prs.py) does not play them and takes the
result of dev from the stored reference. upstream_prs.py --play-same: everything is played, as a check of this.

    run_suite.py --programs FILE    only builds, writes {program: fingerprint} (also phased.py)
    run_suite.py --same FILE        does not play the scenarios of the programs listed there, {suite: [program, ...]}
"""
import fnmatch
import hashlib
import json
import os
import shutil
import subprocess
import sys

import build

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
SUITES = {"examples": ["run_suite.py", "--series", "full"], "phased": ["phased.py"], "low_side": ["phased.py", "--low-side"]}


def fingerprint(exe, arch):
    """Identifies what a program does: its code and data, without the names and the notes of the compiler."""
    bare = exe + ".bare"
    subprocess.run([build.objcopy(arch), "-S", "-R", ".note.gnu.build-id", "-R", ".comment", exe, bare], check=True)
    with open(bare, "rb") as f:
        out = hashlib.sha256(f.read()).hexdigest()
    os.remove(bare)
    return out


def write_programs(path, bins, scen):
    arch = {s["example"]: s.get("arch", "64") for s in scen}
    with open(path, "w") as f:
        json.dump({ex: fingerprint(exe, arch[ex]) for ex, exe in sorted(bins.items())}, f, indent=1)


def programs(lib, suites, out, how, cache):
    """{suite: {program: fingerprint}} of a library folder. It is always compiled at the same place: the path of a file can
    be in the program. ccache, if installed, compiles only what a pull request changes."""
    here = os.path.join(cache, "same")
    os.makedirs(os.path.join(here, "bin"), exist_ok=True)
    link = os.path.join(here, "lib")
    if os.path.islink(link):
        os.remove(link)
    os.symlink(os.path.abspath(lib), link)
    env = dict(os.environ)
    if shutil.which("ccache"):
        for name in {os.path.basename(c) for c in (build.STM32_CXX, build.NOFPU_CXX, build.CXX)}:
            if not os.path.lexists(os.path.join(here, "bin", name)):
                os.symlink(shutil.which("ccache"), os.path.join(here, "bin", name))
        env["PATH"] = os.path.join(here, "bin") + os.pathsep + env["PATH"]
    found = {}
    for s in suites:
        f = os.path.join(here, s + ".json")
        if os.path.exists(f):
            os.remove(f)
        r = subprocess.run([sys.executable, os.path.join(ROOT, "suite", SUITES[s][0])] + SUITES[s][1:] + [
            "--lib", link, "--build", how, "--cache", cache, "--out", os.path.join(out, "same"), "--programs", f],
            env=env, stdout=subprocess.DEVNULL)
        if r.returncode == 0 and os.path.exists(f):  # otherwise nothing is known: everything is played
            with open(f) as fh:
                found[s] = json.load(fh)
    return found


def common(a, b):
    """{suite: [programs that are the same in both]}."""
    return {s: sorted(ex for ex, x in p.items() if b.get(s, {}).get(ex) == x) for s, p in a.items()}


def read(path, suite):
    """The programs of --same FILE, none without a file."""
    if not path:
        return set()
    with open(path) as f:
        return set(json.load(f).get(suite) or [])


def split(scen, programs):
    """(scenarios to play, scenarios of these programs)."""
    return [s for s in scen if s["example"] not in programs], [s for s in scen if s["example"] in programs]


def status_of(ref):
    """The verdict of a test that has the program of dev, from its line of the reference: never a failure of the change."""
    was = ref.get("_status", "pass")
    return "dev fails too" if was in ("fail", "no build") else was


def example(s, ref):
    """(analysis, verdict) of an example that is not played."""
    status = status_of(ref)
    if status == "pass" and any(k.get("processor") == "arm" for k in s.get("known_checks", [])):
        status = "known bug"  # only in ARM code: the stored reference is made on a PC
    return {"measures": {}, "health": [], "info": {}, "events": []}, {"status": status, "checks": [], "same": True}


def phased(s, ref):
    """The same for a run of the end-to-end suite."""
    dev = {p: x for p, x in (ref.get("_phases") or {}).items() if p in s["phase_list"]}
    status = status_of(ref)
    bugs = [k["about"] for k in s.get("known_bugs", []) if fnmatch.fnmatch(s["id"], k["match"])] if status == "known bug" else []
    return {}, {"status": status, "checks": [], "phases": {p: dev.get(p) for p in s["phase_list"]}, "dev": dev,
                "first_fail": next((p for p in s["phase_list"] if dev.get(p) == "fail"), None), "stopped_by": None,
                "init": None, "known_bug": bugs[0] if bugs else None, "repaired": [], "unsure": [], "same": True}


def line(n, total):
    """The sentence of the reports."""
    return "%d of the %d tests were not played: their program is the same as with dev, byte for byte, so their result is too." % (n, total)
