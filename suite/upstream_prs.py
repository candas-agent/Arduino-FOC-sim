#!/usr/bin/env python3
"""Run the quick series on every open pull request of the library whose changes can affect the suite.

For each open PR of --repo (default simplefoc/Arduino-FOC): read its changed files (GitHub REST API), keep it only if
tests/paths.yaml says the change can change a result (a change of the STM32 driver code: the targeted tests stm32_*), skip it if its head commit was already tested (state file),
otherwise run the quick series on it against the stored dev reference. Writes a markdown table (--summary) and keeps
each report under --out/pr-<N>/.

    python3 suite/upstream_prs.py [--repo simplefoc/Arduino-FOC] [--max 20] [--state out/prs/state.json]
A GITHUB_TOKEN in the environment raises the API rate limit (the repository is public: no token is needed to read).
"""
import argparse
import datetime
import json
import os
import subprocess
import sys
import urllib.request

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import path_filter  # noqa: E402

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))


def api(path):
    req = urllib.request.Request("https://api.github.com/" + path, headers={"Accept": "application/vnd.github+json"})
    if os.environ.get("GITHUB_TOKEN"):
        req.add_header("Authorization", "Bearer " + os.environ["GITHUB_TOKEN"])
    with urllib.request.urlopen(req, timeout=60) as r:
        return json.load(r)


def paged(path):
    out, page = [], 1
    while True:
        items = api("%s%sper_page=100&page=%d" % (path, "&" if "?" in path else "?", page))
        out += items
        if len(items) < 100:
            return out
        page += 1


def play(cmd, totals, what=""):
    """Run a suite: PASS, FAIL or ERROR, and its totals line (the last one, which contains `totals`)."""
    r = subprocess.run([sys.executable] + cmd, capture_output=True, text=True)
    last = (r.stdout.strip().splitlines() or ["no output"])[-1]
    print("  " + last, flush=True)
    ended = totals in last  # without it the run stopped before its report
    verdict = {0: "PASS", 1: "FAIL"}.get(r.returncode) if ended else None
    if verdict is None:
        return "%sERROR (%s)" % (what, (r.stderr.strip().splitlines() or ["?"])[-1])
    return "%s%s: %s" % (what, verdict, last.split("->")[0].strip())


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--repo", default="simplefoc/Arduino-FOC")
    ap.add_argument("--max", type=int, default=20, help="most PRs tested in one run")
    ap.add_argument("--out", default=os.path.join(ROOT, "out", "prs"))
    ap.add_argument("--state", default=None, help="tested head commits (default <out>/state.json)")
    ap.add_argument("--summary", default=None, help="markdown summary file (default <out>/summary.md)")
    args = ap.parse_args()
    os.makedirs(args.out, exist_ok=True)
    state_path = args.state or os.path.join(args.out, "state.json")
    state = json.load(open(state_path)) if os.path.exists(state_path) else {}
    spec = path_filter.load()

    rows, tested = [], 0
    for pr in sorted(paged("repos/%s/pulls?state=open" % args.repo), key=lambda p: -p["number"]):
        n, sha = pr["number"], pr["head"]["sha"]
        files = [f["filename"] for f in paged("repos/%s/pulls/%d/files" % (args.repo, n))]
        rel, stm32 = path_filter.relevant(files, spec), path_filter.stm32(files, spec)
        title = pr["title"].replace("|", "/")[:70]
        if not rel and not stm32:
            rows.append((n, title, sha[:8], "skipped: no change to the code the suite compiles"))
            continue
        old = state.get(str(n))
        if old and old["sha"] == sha:
            rows.append((n, title, sha[:8], "%s (tested %s, unchanged since)" % (old["result"], old["date"])))
            continue
        if tested >= args.max:
            rows.append((n, title, sha[:8], "not tested in this run (--max %d)" % args.max))
            continue
        tested += 1
        out = os.path.join(args.out, "pr-%d" % n)
        print("PR #%d %s (%s): %d relevant files" % (n, title, sha[:8], len(rel) + len(stm32)), flush=True)
        lib = "%s@pull/%d" % (args.repo, n)
        results = []
        if rel:
            results.append(play([os.path.join(ROOT, "suite", "run_suite.py"), "--lib", lib, "--series", "quick",
                                 "--plots", "fail", "--out", out], " scenarios, "))
        if stm32:
            results.append(play([os.path.join(ROOT, "suite", "targeted.py"), "--lib", lib, "--filter", "stm32_*",
                                 "--out", os.path.join(out, "stm32")], " cases: ", "STM32 "))
        result = "; ".join(sorted(results, key=lambda x: ("ERROR" not in x, "FAIL" not in x)))
        state[str(n)] = {"sha": sha, "result": result,
                         "date": datetime.datetime.now(datetime.timezone.utc).strftime("%Y-%m-%d")}
        rows.append((n, title, sha[:8], result))
    with open(state_path, "w") as f:
        json.dump(state, f, indent=1, sort_keys=True)
    lines = ["# Quick series on the open pull requests of %s" % args.repo, "",
             "Reference: tests/reference/dev.json. Reports of tested PRs: artifact, folder pr-<number>/.", "",
             "| PR | Title | Head | Result |", "|---|---|---|---|"]
    lines += ["| [#%d](https://github.com/%s/pull/%d) | %s | `%s` | %s |" % (n, args.repo, n, t, s, res)
              for n, t, s, res in rows]
    with open(args.summary or os.path.join(args.out, "summary.md"), "w") as f:
        f.write("\n".join(lines) + "\n")
    print("\n".join(lines))
    return 1 if any(res.startswith(("FAIL", "ERROR", "STM32 FAIL", "STM32 ERROR")) for _, _, _, res in rows) else 0


if __name__ == "__main__":
    sys.exit(main())
