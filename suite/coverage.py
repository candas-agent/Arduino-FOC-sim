#!/usr/bin/env python3
"""The list of what the simulator plays and does not play: docs/coverage.yaml, shown by docs/coverage.md.

    python3 suite/coverage.py             # checks the list, without network
    python3 suite/coverage.py --lib dev   # also that every file of the two libraries is in it
    python3 suite/coverage.py --write     # writes docs/coverage.md again
"""
import argparse
import fnmatch
import os
import sys

import yaml

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import library  # noqa: E402
import run_suite  # noqa: E402

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
PAGE = os.path.join(ROOT, "docs", "coverage.md")
LEVELS = {"motor": "✅ with a motor", "alone": "🔹 without a motor", "none": "❌ not played"}
RUNS = {"phased": ("end-to-end", "phased.md"), "low_side": ("end-to-end, low side", "tests/low_side.md"),
        "stm32": ("end-to-end on a simulated processor", "tests/stm32_end_to_end.md"), "special": ("faults, long runs", "phased.md#special")}


def load(*path):
    with open(os.path.join(ROOT, *path), encoding="utf-8") as f:
        return yaml.safe_load(f)


def tests():
    """{name: page of docs/tests} of the examples and of the families of targeted tests."""
    import upstream_prs as up
    out = {}
    for name in ("examples", "calibration", "features"):
        for x in load("tests", name + ".yaml").get("examples") or {}:
            out[x] = up.described("examples", x)
    for k, f in load("tests", "targeted.yaml")["families"].items():
        out[k] = up.described("targeted", f.get("title", k))
    return out


def entries():
    return [e for p in load("docs", "coverage.yaml")["parts"] for e in p["entries"]]


def problems(known):
    """What is wrong in the list itself."""
    bad, named = [], set()
    for e in entries():
        if e.get("level") not in LEVELS:
            bad.append("%s: unknown level %s" % (e["what"], e.get("level")))
        if (e.get("level") == "none") == bool(e.get("tests")):
            bad.append("%s: %s" % (e["what"], "not played, but tests are named" if e.get("tests") else "no test named"))
        for t in e.get("tests", []):
            found = [t] if t in RUNS else fnmatch.filter(known, t)
            named |= set(found)
            if not found:
                bad.append("%s: no test %s" % (e["what"], t))
    return bad + ["the test %s is in no entry: add it to the one it covers" % t for t in sorted(set(known) - named)]


def unlisted(files, prefix=""):
    """The files of a library that are in no entry, or in several. An entry with `rest` takes what no other one has."""
    globs = [(e, g[len(prefix):]) for e in entries() for g in e.get("files", []) if g.startswith(prefix) and (prefix or ":" not in g)]
    bad = []
    for e, g in globs:
        if not fnmatch.filter(files, g):
            bad.append("%s: no file %s in the library" % (e["what"], g))
    for f in files:
        # the * of a folder does not go into the folders below, ** does
        where = {e["what"] for e, g in globs if fnmatch.fnmatchcase(f, g) and ("**" in g or f.count("/") == g.count("/")) and not e.get("rest")}
        if len(where) > 1:
            bad.append("%s is in several entries: %s" % (f, ", ".join(sorted(where))))
        if not where and not any(e.get("rest") for e, g in globs):
            bad.append("%s is in no entry of docs/coverage.yaml" % f)
    return bad


def changed(old, new, prefix=""):
    """[(level, what, [files])]: the entries of docs/coverage.yaml whose files differ between two versions of a library."""
    def read(lib, f):
        p = os.path.join(lib, f)
        return open(p, "rb").read() if os.path.exists(p) else None
    files = [f for f in sorted(set(sources(old)) | set(sources(new))) if read(old, f) != read(new, f)]
    out, seen = [], set()
    for e in sorted(entries(), key=lambda e: bool(e.get("rest"))):  # the rest last
        globs = [g[len(prefix):] for g in e.get("files", []) if g.startswith(prefix) and (prefix or ":" not in g)]
        mine = [f for f in files if f not in seen and any(fnmatch.fnmatchcase(f, g) and ("**" in g or f.count("/") == g.count("/")) for g in globs)]
        seen |= set(mine)
        if mine:
            out.append((e["level"], e["what"], mine))
    return out + ([("none", "In no entry of docs/coverage.yaml", [f for f in files if f not in seen])] if set(files) - seen else [])


def sources(lib):
    """Its .cpp and .h files below src/."""
    return sorted(os.path.relpath(os.path.join(d, f), lib).replace(os.sep, "/") for d, _, fs in os.walk(os.path.join(lib, "src"))
                  for f in fs if f.endswith((".cpp", ".h")))


def page(known):
    L = ["<!-- written by suite/coverage.py from coverage.yaml: change that file -->", "# What is covered, and what is not", "",
         "What the simulator plays of SimpleFOC `dev`, and what it does not. A test on a simulated board does not prove that a real board works: "
         "the limits common to all are [below](#never).", "",
         "- **%s**: the code runs, a simulated motor turns and its motion is measured" % LEVELS["motor"],
         "- **%s**: the code runs, and what it calculates or writes in the registers is checked" % LEVELS["alone"],
         "- **%s**: a pull request that changes only this is *not testable here*" % LEVELS["none"], "",
         "A check run with each change of this repository makes sure that the tests named here exist, and that every file of the two libraries is in the list.", ""]
    for p in load("docs", "coverage.yaml")["parts"]:
        L += ["## " + p["title"], "", "| What | Played | Tests |", "|---|---|---|"]
        for e in p["entries"]:
            pages = {}
            for t in e.get("tests", []):
                for name in [t] if t in RUNS else fnmatch.filter(known, t):
                    text, to = RUNS.get(name) or (name, known[name] and known[name].replace("docs/", "", 1))
                    pages.setdefault(to, text)  # several tests can share a page: linked once
            links = ["[%s](%s)" % (text, to) for to, text in pages.items()]
            links = links[:6] + (["%d more" % (len(links) - 6)] if len(links) > 7 else links[6:])
            L.append("| %s%s | %s | %s |" % (e["what"], "<br>" + e["note"] if e.get("note") else "", LEVELS[e["level"]], ", ".join(links)))
        L.append("")
    x = load("docs", "coverage.yaml")["lines"]
    L += ["## Lines executed", "", "| Code | Lines executed | |", "|---|---|---|"] + ["| %s | %s | %s |" % tuple(r) for r in x["rates"]]
    L += ["", "Measured on %s on %s. A line executed is not a line checked: this only tells what no test reaches. The code of the Arduino Uno "
          "and Mega is played in an emulator and not counted here." % (x["date"], x["library"]), ""]
    L += ['## <a name="never"></a>What no test shows', "",
          "- **The computing time**: the duration of `loop()` is a setting, not a measure. A change that makes the library slower is not seen.",
          "- **The electrical noise** of the switching, a bad wiring, the heat of a real board.",
          "- **The comparison with a real motor**: the motor model agrees with an independent circuit simulator and with formulas "
          "([tests of the tool](../README.md#testing-the-tool)). Its comparison with real boards is not published yet.",
          "- **The absence of bugs**: a mode can be played and still hide a bug in a combination that nobody tried. The known ones are in the "
          "[list of bugs](https://candas-agent.github.io/Arduino-FOC-sim/bugs/).", ""]
    return "\n".join(L)


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--lib", help="library whose files must all be listed (suite/library.py), with the pinned drivers library")
    ap.add_argument("--write", action="store_true", help="write docs/coverage.md")
    ap.add_argument("--since", metavar="REF", help="only list what changed in the library from this version to --lib (default dev), and "
                    "whether it is played: to decide what to adapt at a release of SimpleFOC (docs/simplefoc-releases.md)")
    ap.add_argument("--drivers-since", metavar="REF", help="the same for Arduino-FOC-drivers, up to the version the tests use")
    args = ap.parse_args()
    if args.since or args.drivers_since:
        cache = os.path.join(ROOT, ".cache", "lib")
        for since, now, prefix in ((args.since, args.lib or "dev", ""), (args.drivers_since, run_suite.DEFAULT_DRIVERS, "drivers:")):
            if since:
                since = "simplefoc/Arduino-FOC-drivers@" + since if prefix and "@" not in since else since
                print("## %s -> %s\n" % (since, now))
                for level, what, files in changed(*(library.resolve(x, cache)["path"] for x in (since, now)), prefix):
                    print("- %s: %s\n  %s" % (LEVELS[level], what, ", ".join("`%s`" % f.replace("src/", "", 1) for f in files)))
                print()
        return 0
    known = tests()
    bad = problems(known)
    text = page(known)
    if args.write:
        with open(PAGE, "w", encoding="utf-8") as f:
            f.write(text)
    elif not os.path.exists(PAGE) or open(PAGE, encoding="utf-8").read() != text:
        bad.append("docs/coverage.md is not up to date: python3 suite/coverage.py --write")
    if args.lib:
        cache = os.path.join(ROOT, ".cache", "lib")
        bad += unlisted(sources(library.resolve(args.lib, cache)["path"]))
        bad += unlisted(sources(library.resolve(run_suite.DEFAULT_DRIVERS, cache)["path"]), "drivers:")
    print("\n".join("FAIL  " + x for x in bad) or "coverage: %d entries, %d tests, all in order" % (len(entries()), len(known)))
    return 1 if bad else 0


if __name__ == "__main__":
    sys.exit(main())
