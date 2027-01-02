#!/usr/bin/env python3
"""The table of the pull requests and their reports as web pages, next to the replays (branch replays, GitHub Pages).

    python3 suite/pr_site.py --from out/prs --site ../replays

index.html is the table, reports/<N>/index.html the report of a pull request. reports/table.json and
reports/<N>/report.md keep the results: a run on a few pull requests changes these only, a run on all the open ones
removes those that are closed. The likely causes (docs/pr-causes.yaml) and the links to the replays are added again
each time: a cause written for an older commit disappears. drivers/ holds the same table and reports for the drivers library. bugs/index.html is the list of the known bugs of the library
(docs/known-bugs.yaml), with the state of their pull requests. pr/ (the replays) is not touched.
"""
import argparse
import html
import os
import re
import shutil
import sys

import markdown
import yaml

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import library  # noqa: E402
import upstream_prs as up  # noqa: E402

CSS = """:root{color-scheme:light dark;--rule:light-dark(#d0d7de,#3d444d);--link:light-dark(#0969da,#4493f8);--head:light-dark(#f6f8fa,#151b23)}
body{font:16px/1.5 system-ui,sans-serif;max-width:1100px;margin:auto;padding:16px;overflow-wrap:break-word}
h1{font-size:24px;line-height:1.25}h2{font-size:19px;margin-top:28px}h3{font-size:17px;line-height:1.3;margin:24px 0 4px}h3~p{margin:4px 0}h3~ul{margin:4px 0;padding-left:20px}a{color:var(--link)}
code{font-size:85%;background:var(--head);border-radius:4px;padding:1px 4px}
.t{overflow-x:auto}table{border-collapse:collapse}th,td{border:1px solid var(--rule);padding:6px 10px;text-align:left;vertical-align:top;overflow-wrap:normal}
th{background:var(--head)}td code{overflow-wrap:anywhere}td:first-child{min-width:130px}.table td:last-child{min-width:170px}"""


def web(text, title, kind):
    """A page from the Markdown of a report. Titles are written by anybody: only plain links are kept."""
    body = markdown.markdown(text, extensions=["tables", "sane_lists"])
    body = re.sub(r'href="(?!https://|\.\./|reports/|bugs/|drivers/)[^"]*"', 'href="#"', body)
    body = re.sub(r"<img\b[^>]*>", "", body)  # no picture from another site
    body = body.replace("<table>", '<div class="t"><table>').replace("</table>", "</table></div>")
    return ('<!DOCTYPE html>\n<html lang="en">\n<head>\n<meta charset="utf-8">\n'
            '<meta name="viewport" content="width=device-width, initial-scale=1">\n<title>%s</title>\n<style>%s</style>\n'
            '</head>\n<body class="%s">\n%s\n</body>\n</html>\n') % (html.escape(title), CSS, kind, body)


def put(path, text):
    os.makedirs(os.path.dirname(path), exist_ok=True)
    with open(path, "w", encoding="utf-8") as f:
        f.write(text)


SEVERITY = {"severe": ("🔴 Severe", "The current or the motor gets out of control, or a transistor is on when it should be off."),
            "medium": ("🟠 Medium", "The motor or a sensor does something wrong in a normal use."),
            "minor": ("🟡 Minor", "Small effect, or rare.")}


def bugs():
    with open(os.path.join(up.ROOT, "docs", "known-bugs.yaml"), encoding="utf-8") as f:
        return yaml.safe_load(f)


def numbered(ref, repo):
    """(repository, number) of a reference of known-bugs.yaml: 573, or drivers#109."""
    name, _, n = str(ref).rpartition("#")
    return repo + "-" + name if name else repo, int(n)


def of_other(ref):
    return "#" in str(ref)


def state_of(ref, repo, opened):
    """open, merged or closed; None if GitHub does not answer. opened: numbers of the table, open when it was made."""
    where, n = numbered(ref, repo)
    if ref in opened:
        return "open"
    try:
        p = up.api("repos/%s/pulls/%d" % (where, n))
    except OSError:  # also the errors of urllib
        return None
    return "merged" if p.get("merged_at") else p["state"]


FIXES = "candas-agent/Arduino-FOC"  # where the branches "fix" of known-bugs.yaml are


def fix_link(ref):
    """Link to a correction that is not in a pull request: fix/name, or drivers#fix/name; a list: all of them."""
    if isinstance(ref, list):
        return " and ".join(fix_link(r) for r in ref)
    name, _, branch = ref.rpartition("#")
    return "[%s](https://github.com/%s%s/compare/dev...%s)" % ("`%s`" % branch if branch.startswith("fix/") else "branch", FIXES, "-" + name if name else "", branch)


def table(data, repo):
    """One line per bug with its correction, for the notes of a release (--table)."""
    L = []
    for s, (name, _) in SEVERITY.items():
        rows = [b for b in data["bugs"] if b["severity"] == s]
        L += ["### %s (%d)" % (name, len(rows)), "", "| Bug | Correction | Tried in the simulator |", "|---|---|---|"]
        for b in rows:
            fixes = ["PR [%s](https://redirect.github.com/%s/pull/%d)" % (str(n).replace("#", " "), *numbered(n, repo)) for n in b.get("prs", [])]
            fixes += [fix_link(b["fix"])] if b.get("fix") else []
            L.append("| %s | %s | %s |" % (b["title"].replace("|", "\\|"), ", ".join(fixes) + (" (in part)" if fixes and b.get("part") else "") or "none", b.get("tried") or ("not tried" if fixes else "")))
        L.append("")
    return "\n".join(L)


def bugs_text(data, repo, opened):
    """The page of the known bugs. opened: the pull requests of the tables that have a report here (573, drivers#109)."""
    def link(ref, kind):
        where, n = numbered(ref, repo)
        return "[%s%s #%d](https://github.com/%s/%s/%d)" % (
            "Arduino-FOC-drivers " if where != repo else "", "pull request" if kind == "pull" else "issue", n, where, kind, n)

    parts, count = {s: [] for s in [*SEVERITY, "fixed"]}, {"new": 0, "issue": 0, "pull": 0}
    for b in data["bugs"]:
        prs, issues, part = b.get("prs", []), b.get("issues", []), b.get("part")
        states = {str(n): state_of(n, repo, opened) for n in prs}
        fixed = bool(prs) and not part and all(s == "merged" for s in states.values())
        live = [n for n in prs if states[str(n)] in ("open", None)]
        L = []
        if prs:
            for n in prs:
                s = states[str(n)]
                L.append("%s%s%s" % ({"merged": "Fixed in dev by ", "closed": "Closed without being merged: "}.get(s, "Fix proposed: "), link(n, "pull"),
                         ", [what it changes on the simulator](../%sreports/%d/)" % (
                             "drivers/" if of_other(n) else "", numbered(n, repo)[1]) if s == "open" and n in opened else ""))
        if issues:
            L.append("Reported: " + ", ".join(link(n, "issues") for n in issues) + ("" if prs or b.get("fix") else ". No fix proposed"))
        if not prs and not issues:
            L.append("**Not reported**" + ("" if b.get("fix") else ", no fix proposed"))
        if b.get("fix") and not fixed:
            L.append("Correction written, tried here, not proposed yet: " + fix_link(b["fix"]))
        if part:
            L.append("But: " + part)
        if b.get("tried") and not fixed:
            L.append("The correction in the simulator: " + b["tried"])
        if not fixed:
            count["pull" if live else "issue" if issues or prs else "new"] += 1
        tests = ["[%s](%s)" % (t, up.page("docs/tests/%s.md" % t)) for t in b.get("tests", [])]
        L.append("Seen " + "; ".join((["in the tests " + ", ".join(tests)] if tests else []) + ([b["seen"]] if b.get("seen") else [])))
        parts["fixed" if fixed else b["severity"]] += ["### " + b["title"], "", b["what"], ""] + ["- " + x for x in L] + [""]
    T = ["# Known bugs of %s" % repo, "",
         "%d bugs of the `dev` version, the most serious first: **%d not reported**, %d reported without a fix, %d with a fix proposed in a pull request." % (
             sum(count.values()), count["new"], count["issue"], count["pull"]), "",
         "Found by the simulator, by tests on real boards, or by reading the code. Wrong settings and missing protections are not here. "
         "The list and the severity are written by an AI (Claude). *Not reported* means that no issue or pull request was found on %s." % data["checked"], "",
         "[All the open pull requests](../)", ""]
    for s, (name, about) in {**SEVERITY, "fixed": ("✅ Fixed in dev", "The pull request is merged.")}.items():
        if parts[s]:
            T += ["## %s (%d)" % (name, sum(x.startswith("### ") for x in parts[s])), "", about, ""] + parts[s]
    return "\n".join(T + ["[All the open pull requests](../)", ""])


def update(src, site, links):
    """Adds the results of src (the out folder of upstream_prs.py) to the site, and writes its pages again. Returns the table."""
    new, plan = up.read(os.path.join(src, "summary.json")), up.read(os.path.join(src, "plan.json"), {})
    root = os.path.join(site, "drivers") if up.of_drivers(new["repo"]) else site
    table = os.path.join(root, "reports", "table.json")
    old = up.read(table, {"rows": []})
    same = old.get("dev") == new["dev"]
    rows = {r["pr"]: r for r in old["rows"]}
    for r in new["rows"]:
        page = os.path.join(src, "pr-%d" % r["pr"], "overview.md")
        if r["verdict"] == "error" and r["pr"] in rows:  # a run that failed does not hide the last result
            continue
        if os.path.exists(page):
            put(os.path.join(root, "reports", str(r["pr"]), "report.md"), open(page, encoding="utf-8").read())
        rows[r["pr"]] = r
    if plan.get("all"):
        for n in set(rows) - {r["pr"] for r in new["rows"]}:
            shutil.rmtree(os.path.join(root, "reports", str(n)), ignore_errors=True)
            del rows[n]
    data = {"repo": new["repo"], "dev": new["dev"] if same or plan.get("all") or not old.get("dev") else old["dev"],
            "rows": sorted(rows.values(), key=up.position)}
    up.write(table, data)
    pages(site, links)
    return data


def reports(root, links):
    """Writes the reports of a table; returns the table, with the page of each one. None: no such table."""
    data = up.read(os.path.join(root, "reports", "table.json"))
    for r in data["rows"] if data else []:
        page = os.path.join(root, "reports", str(r["pr"]), "report.md")
        r["report"] = "reports/%d/" % r["pr"] if os.path.exists(page) else None
        if r["report"]:
            text = up.with_notes(open(page, encoding="utf-8").read(), r, links) + "\n\n[All the pull requests](../../)\n"
            put(os.path.join(os.path.dirname(page), "index.html"), web(text, "#%d %s" % (r["pr"], r["title"]), "report"))
    return data


def pages(site, links):
    """The two tables, linked to each other, and the known bugs."""
    data, drivers = reports(site, links), reports(os.path.join(site, "drivers"), {})
    if drivers:
        text = up.table_text(drivers["repo"], drivers["dev"], [(r, r) for r in drivers["rows"]])
        if data:
            text = text.replace("\n", "\n\n[Pull requests of the main library](../) · [Known bugs](../bugs/)\n", 1)
        put(os.path.join(site, "drivers", "index.html"), web(text, "Open pull requests of %s, simulated" % drivers["repo"], "table"))
    if data:
        text = up.table_text(data["repo"], data["dev"], [(r, r) for r in data["rows"]], links)
        more = "[Pull requests of the drivers library](drivers/) (%d)\n\n" % sum(r["pr"] > 0 for r in drivers["rows"]) if drivers else ""
        text = text.replace("\n", "\n\n%s[Known bugs of the library, the most serious first](bugs/)\n" % more, 1)
        opened = {up.known_as(r) for d in (data, drivers) if d for r in d["rows"] if r["report"]}
        put(os.path.join(site, "bugs", "index.html"), web(bugs_text(bugs(), data["repo"], opened), "Known bugs of %s" % data["repo"], "bugs"))
        put(os.path.join(site, "index.html"), web(text, "Open pull requests of %s, simulated" % data["repo"], "table"))


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--table", action="store_true", help="print the list of the bugs with their corrections, for the notes of a release, and stop")
    ap.add_argument("--from", dest="src", default=os.path.join(up.ROOT, "out", "prs"))
    ap.add_argument("--site", help="a checkout of the branch replays")
    args = ap.parse_args()
    if args.table:
        print(table(bugs(), library.DEFAULT_REPO))
        return
    if not args.site:
        ap.error("--site is missing")
    there = os.path.join(args.site, "pr")
    links = {int(n): "%s/pr/%s/" % (up.SITE, n) for n in (os.listdir(there) if os.path.isdir(there) else []) if n.isdigit()}
    data = update(args.src, args.site, links)
    print("%d pull requests, %d replays -> %s" % (len(data["rows"]), len(links), args.site))


if __name__ == "__main__":
    main()
