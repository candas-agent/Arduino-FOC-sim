#!/usr/bin/env python3
"""The table of the pull requests and their reports as web pages, next to the replays (branch replays, GitHub Pages).

    python3 suite/pr_site.py --from out/prs --site ../replays

index.html is the table, reports/<N>/index.html the report of a pull request. reports/table.json and
reports/<N>/report.md keep the results: a run on a few pull requests changes these only, a run on all the open ones
removes those that are closed. The likely causes (docs/pr-causes.yaml) and the links to the replays are added again
each time: a cause written for an older commit disappears. pr/ (the replays) is not touched.
"""
import argparse
import html
import os
import re
import shutil
import sys

import markdown

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import upstream_prs as up  # noqa: E402

CSS = """:root{color-scheme:light dark;--rule:light-dark(#d0d7de,#3d444d);--link:light-dark(#0969da,#4493f8);--head:light-dark(#f6f8fa,#151b23)}
body{font:16px/1.5 system-ui,sans-serif;max-width:1100px;margin:auto;padding:16px;overflow-wrap:break-word}
h1{font-size:24px;line-height:1.25}h2{font-size:19px;margin-top:28px}a{color:var(--link)}
code{font-size:85%;background:var(--head);border-radius:4px;padding:1px 4px}
.t{overflow-x:auto}table{border-collapse:collapse}th,td{border:1px solid var(--rule);padding:6px 10px;text-align:left;vertical-align:top;overflow-wrap:normal}
th{background:var(--head)}td code{overflow-wrap:anywhere}td:first-child{min-width:130px}.table td:last-child{min-width:170px}"""


def web(text, title, kind):
    """A page from the Markdown of a report. Titles are written by anybody: only plain links are kept."""
    body = markdown.markdown(text, extensions=["tables", "sane_lists"])
    body = re.sub(r'href="(?!https://|\.\./|reports/)[^"]*"', 'href="#"', body)
    body = re.sub(r"<img\b[^>]*>", "", body)  # no picture from another site
    body = body.replace("<table>", '<div class="t"><table>').replace("</table>", "</table></div>")
    return ('<!DOCTYPE html>\n<html lang="en">\n<head>\n<meta charset="utf-8">\n'
            '<meta name="viewport" content="width=device-width, initial-scale=1">\n<title>%s</title>\n<style>%s</style>\n'
            '</head>\n<body class="%s">\n%s\n</body>\n</html>\n') % (html.escape(title), CSS, kind, body)


def put(path, text):
    os.makedirs(os.path.dirname(path), exist_ok=True)
    with open(path, "w", encoding="utf-8") as f:
        f.write(text)


def update(src, site, links):
    """Adds the results of src (the out folder of upstream_prs.py) to the site, and writes its pages again."""
    new, plan = up.read(os.path.join(src, "summary.json")), up.read(os.path.join(src, "plan.json"), {})
    table = os.path.join(site, "reports", "table.json")
    old = up.read(table, {"rows": []})
    same = old.get("dev") == new["dev"]
    rows = {r["pr"]: r for r in old["rows"]}
    for r in new["rows"]:
        page = os.path.join(src, "pr-%d" % r["pr"], "overview.md")
        if r["verdict"] == "error" and r["pr"] in rows:  # a run that failed does not hide the last result
            continue
        if os.path.exists(page):
            put(os.path.join(site, "reports", str(r["pr"]), "report.md"), open(page, encoding="utf-8").read())
        rows[r["pr"]] = r
    if plan.get("all"):
        for n in set(rows) - {r["pr"] for r in new["rows"]}:
            shutil.rmtree(os.path.join(site, "reports", str(n)), ignore_errors=True)
            del rows[n]
    data = {"repo": new["repo"], "dev": new["dev"] if same or plan.get("all") or not old.get("dev") else old["dev"],
            "rows": sorted(rows.values(), key=up.position)}
    up.write(table, data)
    for r in data["rows"]:
        page = os.path.join(site, "reports", str(r["pr"]), "report.md")
        r["report"] = "reports/%d/" % r["pr"] if os.path.exists(page) else None
        if r["report"]:
            text = up.with_notes(open(page, encoding="utf-8").read(), r, links) + "\n\n[All the pull requests](../../)\n"
            put(os.path.join(os.path.dirname(page), "index.html"), web(text, "#%d %s" % (r["pr"], r["title"]), "report"))
    text = up.table_text(data["repo"], data["dev"], [(r, r) for r in data["rows"]], links)
    put(os.path.join(site, "index.html"), web(text, "Open pull requests of %s, simulated" % data["repo"], "table"))
    return data


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--from", dest="src", default=os.path.join(up.ROOT, "out", "prs"))
    ap.add_argument("--site", required=True, help="a checkout of the branch replays")
    args = ap.parse_args()
    there = os.path.join(args.site, "pr")
    links = {int(n): "%s/pr/%s/" % (up.SITE, n) for n in (os.listdir(there) if os.path.isdir(there) else []) if n.isdigit()}
    data = update(args.src, args.site, links)
    print("%d pull requests, %d replays -> %s" % (len(data["rows"]), len(links), args.site))


if __name__ == "__main__":
    main()
