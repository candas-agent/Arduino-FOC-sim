#!/usr/bin/env python3
"""The documentation: links between the files of this repository, and a page in simple words for each test. No network."""
import glob
import os
import re
import sys

import yaml

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, os.path.join(ROOT, "suite"))
import pr_site  # noqa: E402
import targeted  # noqa: E402
import upstream_prs as up  # noqa: E402


def read(path):
    with open(path, encoding="utf-8") as f:
        return f.read()


def anchors(path):
    """The places of a page a link can go to: its <a name> and its titles, named as GitHub does."""
    text = read(path)
    res = set(re.findall(r'<a name="([^"]+)"', text))
    for title in re.findall(r"^#+ (.*)$", text, re.M):
        title = re.sub(r"\[([^\]]*)\]\([^)]*\)", r"\1", re.sub(r"<[^>]+>", "", title)).strip().lower()
        res.add(re.sub(r"[^\w\- ]", "", title).replace(" ", "-"))
    return res


def broken_links(pages):
    bad = []
    for page in pages:
        for link in re.findall(r"\]\(([^)\s]+)\)", read(page)):
            if re.match(r"\w+:", link):
                continue
            path, _, place = link.partition("#")
            to = os.path.normpath(os.path.join(os.path.dirname(page), path)) if path else page
            if not os.path.exists(to):
                bad.append("%s: %s does not exist" % (os.path.relpath(page, ROOT), link))
            elif place and (not to.endswith(".md") or place not in anchors(to)):  # a line number moves with each change
                bad.append("%s: %s, no such place" % (os.path.relpath(page, ROOT), link))
    return bad


def main():
    pages = [os.path.join(ROOT, x) for x in ("README.md", "AGENTS.md")] + glob.glob(os.path.join(ROOT, "docs", "**", "*.md"), recursive=True)
    bad = broken_links(pages)
    tests = {}
    for name in ("examples.yaml", "features.yaml"):
        tests.update(yaml.safe_load(read(os.path.join(ROOT, "tests", name)))["examples"])
    groups = [("examples", x) for x in tests] + [("targeted", f.get("title", k)) for k, f in yaml.safe_load(
        read(os.path.join(ROOT, "tests", "targeted.yaml")))["families"].items()]
    bad += ["%s: no page in docs/tests" % g for s, g in groups if not up.described(s, g)]
    bad += ["pr-causes.yaml, %s: %s is missing" % (n, k) for n, c in up.notes()["causes"].items()
            for k in ("head", "short", "text", "checked") if not c.get(k)]
    bad += ["known-bugs.yaml, %s: %s" % (b.get("title"), what) for b in pr_site.bugs()["bugs"] for what, wrong in (
        ("no title or description", not b.get("title") or not b.get("what")), ("unknown severity", b.get("severity") not in pr_site.SEVERITY),
        ("fix is not the name of a branch", not re.fullmatch(r"((drivers#)?[a-z0-9/-]+ ?)+", " ".join(b["fix"]) if isinstance(b.get("fix"), list) else b.get("fix", "none"))),
        ("tried without a correction", b.get("tried") and not b.get("fix") and not b.get("prs")),
        ("nothing says where it was seen", not b.get("tests") and not b.get("seen")),
        ("a page of docs/tests is missing", not all(os.path.exists(os.path.join(ROOT, "docs", "tests", t + ".md")) for t in b.get("tests", [])))) if wrong]
    spec, explained = yaml.safe_load(read(os.path.join(ROOT, "tests", "targeted.yaml"))), targeted.doc_help()
    titles = {(s, c) for s in spec["columns"] for c in spec["columns"][s]}
    titles |= {("case", spec["labels"].get(x, x)) for f in spec["families"].values() if f.get("columns") for x in f["axes"]}
    bad += ["docs/targeted.md, column %s: no %s" % (c, targeted.anchor(s, c)) for s, c in sorted(titles) if targeted.anchor(s, c) not in explained]
    print("\n".join("FAIL  " + x for x in bad) or "documentation: %d pages, %d tests, all passed" % (len(pages), len(groups)))
    return 1 if bad else 0


if __name__ == "__main__":
    sys.exit(main())
