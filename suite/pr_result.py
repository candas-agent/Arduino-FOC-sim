#!/usr/bin/env python3
"""The result of one pull request in a few lines (docs/check-each-pr.md), from the short.json that upstream_prs.py --report
writes: the check of the pull request (library-pr.yml) and the comment in it (library-pr-comment.yml).

    python3 suite/pr_result.py short.json --check                       # one line; exit code 1 when something breaks
    python3 suite/pr_result.py short.json --comment --run URL --commit SHA

short.json comes from a machine that ran the code of the pull request, and the comment is written with more rights than
this code has: nothing of the file is copied as it is. Only numbers, known words, and names of tests in plain characters.
"""
import argparse
import json
import os
import re
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import program_size  # noqa: E402
import upstream_prs as up  # noqa: E402

MARK = "<!-- arduino-foc-sim: result -->"  # finds the comment again: it is updated, not written twice
ROWS = 8
SAY = {"breaks": "tests that pass on dev fail with this change", "fixes": "tests that fail on dev pass with this change",
       "differs": "some tests that fail on dev fail in another way", "same": "same results as dev",
       "not testable": "nothing to test here: the simulator does not compile what this change touches",
       "conflict": "not tested: conflict with dev", "error": "no result: a machine did not run to the end"}


def count(x):
    return x if type(x) is int and 0 <= x < 100000 else 0


def size_of(x):
    """The size verdict (program_size.verdict) with numbers only, None if it is not complete."""
    def number(n):
        return n if type(n) is int and abs(n) < 1000000 else None
    if not isinstance(x, dict) or not all(isinstance(x.get(b), dict) for b in program_size.BOARDS):
        return None
    out = {b: {"broken": count(x[b].get("broken")), "too_big": count(x[b].get("too_big")), "least": number(x[b].get("least")), "most": number(x[b].get("most"))}
           for b in program_size.BOARDS}
    return out if all((v["least"] is None) == (v["most"] is None) for v in out.values()) else None


def load(path):
    """The file with only what is expected in it."""
    with open(path, encoding="utf-8") as f:
        raw = json.load(f)
    raw = raw if isinstance(raw, dict) else {}
    r = {"verdict": raw.get("verdict"), "errors": count(raw.get("errors")), "suites": {}}
    if not isinstance(r["verdict"], str) or r["verdict"] not in SAY:
        r["verdict"] = "error"
    r["size"] = size_of(raw.get("size"))
    suites = raw.get("suites") if isinstance(raw.get("suites"), dict) else {}
    for s in up.SUITES:
        x = suites.get(s)
        if isinstance(x, dict):
            r["suites"][s] = {"n": count(x.get("n")), **{
                k: {g: count(n) for g, n in x[k].items() if count(n)} if isinstance(x.get(k), dict) else {} for k in ("breaks", "fixes")}}
    return r


def total(r, kind):
    return sum(sum(s[kind].values()) for s in r["suites"].values())


def headline(r):
    sign = up.RESULT[r["verdict"]].split()[0]
    text = SAY[r["verdict"]]
    if r["verdict"] in ("breaks", "fixes") and total(r, r["verdict"]):
        n = total(r, r["verdict"])
        text = "%d %s" % (n, text) if n > 1 else {"breaks": "1 test that passes on dev fails with this change",
                                                  "fixes": "1 test that fails on dev passes with this change"}[r["verdict"]]
    if r["verdict"] == "breaks" and r["errors"]:
        text = "does not compile" + ("; " + text if total(r, "breaks") else "")
    if r["verdict"] == "breaks" and total(r, "fixes"):
        text += ", %d fixed" % total(r, "fixes")
    return sign, text


def group_link(s, group):
    """The name of a group of tests, linked to its page. Unknown characters: not shown."""
    if not re.fullmatch(r"[\w ,.()/+-]{1,80}", group, re.ASCII):
        return "other tests"
    page = up.described(s, group)
    return "[`%s`](%s)" % (group, up.page(page)) if page else "`%s`" % group


def comment(r, run, commit):
    sign, text = headline(r)
    L = [MARK, "### %s Simulator: %s" % (sign, text), ""]
    if r["suites"]:
        L += ["| Tests | Played | Breaks | Fixes |", "|---|---|---|---|"]
        L += ["| %s | %d | %d | %d |" % (up.suite_link(s), x["n"], sum(x["breaks"].values()), sum(x["fixes"].values()))
              for s, x in r["suites"].items()] + [""]
    for kind, title in (("breaks", "Breaks"), ("fixes", "Fixes")):
        rows = {}
        for s, x in r["suites"].items():
            for g, n in x[kind].items():  # the end-to-end and the low-side suites have the same groups
                rows[group_link(s, g)] = rows.get(group_link(s, g), 0) + n
        rows = sorted(rows.items(), key=lambda x: (-x[1], x[0]))
        if rows:
            L.append("**%s:** %s%s" % (title, ", ".join("%s (%d)" % x for x in rows[:ROWS]),
                                       ", and %d more groups" % (len(rows) - ROWS) if len(rows) > ROWS else ""))
            L.append("")
    if r["size"]:
        L += ["**[Flash](%s):** %s" % (up.page("docs/size.md"), "no change" if program_size.same(r["size"]) else "; ".join(program_size.say(r["size"])) + " (bytes)"), ""]
    L += ["[Full report](%s) of commit %s, merged into dev. A difference with dev on a simulated board and motor, not a "
          "judgement: a change can move a result on purpose." % (run, commit[:10])]
    return "\n".join(L + [""])


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("file")
    ap.add_argument("--comment", action="store_true")
    ap.add_argument("--check", action="store_true")
    ap.add_argument("--run", default="", help="address of the page of the run")
    ap.add_argument("--commit", default="")
    args = ap.parse_args()
    r = load(args.file)
    if args.comment:
        print(comment(r, args.run, args.commit))
        return 0
    bad = r["verdict"] in ("breaks", "conflict", "error")
    print("::%s title=Simulator::%s. The report is on the page of this run (Summary)." % ("error" if bad else "notice", headline(r)[1]))
    return 1 if bad else 0


if __name__ == "__main__":
    sys.exit(main())
