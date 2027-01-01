"""Report of a suite run: report.md (summary first, then the failed checks, then every scenario), results.json
(everything measured) and one plot per scenario (true speed / angle / current of the model, setpoints, settled
windows, monitor events)."""
import functools
import importlib.util
import json
import os
import re
import subprocess

import library
import share

UNITS = {"speed": "rad/s", "iq": "A", "angle": "rad", "id": "A"}


def fmt(x):
    if x is None:
        return "-"
    if isinstance(x, float):
        if x != x:
            return "nan"
        return "%.4g" % x
    return str(x)


def describe(c):
    if "detail" in c and "value" not in c:
        return c["detail"]
    s = "value %s" % fmt(c.get("value"))
    if c.get("kind") == "reference":
        if c.get("ref") is None:
            return s + " (%s)" % c.get("detail", "no reference")
        if c.get("range"):
            s += ", dev from %s to %s" % tuple(fmt(x) for x in c["range"])
        if c.get("lower_is_better"):
            return s + ", reference %s, allowed <= %s" % (fmt(c["ref"]), fmt(c["limit"]))
        return s + ", reference %s, allowed +- %s" % (fmt(c["ref"]), fmt(c["limit"]))
    if c.get("kind") == "limit":
        return s + ", limit %s" % fmt(c["limit"])
    return s


def plot(path, s, a):
    import matplotlib
    matplotlib.use("Agg")
    import matplotlib.pyplot as plt
    tr = a["trace"]
    t = tr["t"]
    qty = []
    for p in s["phases"]:
        if p["quantity"] not in qty:
            qty.append(p["quantity"])
    qty = qty or ["speed"]  # nothing measured (replies, random scripts): show the speed
    bus = a.get("bus")
    rows = len(qty) + (2 if bus else 1)
    fig, axes = plt.subplots(rows, 1, figsize=(9, 2.2 * rows), sharex=True)
    col = {"speed": "w", "iq": "iq", "angle": "angle", "id": "id"}
    for ax, q in zip(axes, qty):
        ax.plot(t, tr[col[q]], lw=0.8, color="#1f5fa8", label="true %s" % q)
        for k, p in enumerate(s["phases"]):
            if p["quantity"] != q:
                continue
            t1 = s["phases"][k + 1]["t"] if k + 1 < len(s["phases"]) else s["tsim"]
            if p["target"] is not None:
                ax.hlines(p["target"], p["t"], t1, colors="#d9822b", lw=1, linestyles="--")
            for key, ph in a["measures"].items():
                if ph["t0"] == p["t"] and ph["quantity"] == q:
                    ax.axvspan(ph["steady_from"], t1, color="#2e9e5b", alpha=0.08, lw=0)
        ax.set_ylabel("%s [%s]" % (q, UNITS[q]))
        ax.grid(alpha=0.3)
    if bus:
        axes[-1].plot(bus["t"], bus["vbus"], lw=0.8, color="#b5541c")
        axes[-1].set_ylabel("bus [V]")
        axes[-1].grid(alpha=0.3)
    ax = axes[len(qty)]
    ax.plot(t, tr["iq"], lw=0.6, color="#7a3fa0", label="iq")
    ax.plot(t, tr["id"], lw=0.6, color="#999999", label="id")
    ax.set_ylabel("current [A]")
    ax.legend(loc="upper right", fontsize=7)
    ax.grid(alpha=0.3)
    for e in a.get("events", []):
        for x in axes:
            x.axvline(float(e["first"]) - a["info"].get("t_setup", 0), color="#c0392b", lw=0.8)
    axes[-1].set_xlabel("time after setup() [s]   (green: settled, dashed: setpoint, red: monitor event)")
    axes[0].set_title(s["id"], fontsize=9)
    axes[0].set_xlim(left=-0.2)
    fig.tight_layout()
    fig.savefig(path, dpi=80)
    plt.close(fig)


def short_reason(v):
    """One short line on why a scenario failed (its first failed check)."""
    if v.get("no_build"):
        return code(v["checks"][0]["detail"])
    bad = [c for c in v["checks"] if not c["ok"]]
    if not bad:
        return ""
    c = bad[0]
    if c["name"].startswith("monitor "):
        txt = "%s (peak %s)" % (c["name"][8:], c["detail"].rsplit("peak ", 1)[-1])
    elif "value" not in c:
        txt = "%s: %s" % (c["name"], c["detail"])
    elif c.get("kind") == "reference" and c.get("ref") is not None:
        txt = "%s %s (dev %s)" % (c["name"], fmt(c["value"]), fmt(c["ref"]))
    else:
        txt = "%s %s (limit %s)" % (c["name"], fmt(c["value"]), fmt(c.get("limit")))
    return txt + (" +%d more" % (len(bad) - 1) if len(bad) > 1 else "")


def only_measures(v):
    """Everything that failed is a measure further from the one of dev than its margin: every limit of its own is held,
    nothing stopped, no monitor."""
    bad = [c for c in v["checks"] if not c["ok"]]
    return bool(bad) and not v.get("no_build") and all(c.get("kind") == "reference" and "value" in c for c in bad)


def build_count(lib, verdicts):
    """" (9 of them not compiled)" for the totals; a broken library file that no test uses is counted too."""
    n = sum(bool(v.get("no_build")) and v["status"] == "fail" for v in verdicts)
    if n:
        return " (%d of them not compiled)" % n
    return " (but %d library file(s) do not compile)" % len(lib["build_errors"]) if lib.get("build_errors") else ""


def code(s):
    """Inline code that keeps a table cell in one piece."""
    return "`%s`" % s.replace("`", "'").replace("|", "/")


SYMBOLS = {"pass": "✅", "fail": "❌"}


def cell(now, ref):
    """One symbol, or reference → this version when both ran and differ. Any other result: part of the test, but not
    played (a failure before, no build)."""
    if now not in SYMBOLS:
        return "➖"
    return SYMBOLS[ref] + "→" + SYMBOLS[now] if ref in SYMBOLS and ref != now else SYMBOLS[now]


def legend(ref_label=None):
    """The explanation of the symbols, under a table."""
    L = ["", "✅ passed, ❌ failed, ➖ skipped after a failure, empty: not part of this test", ""]
    if ref_label:
        L += ["An arrow compares with %s (%s → this version); one symbol: same result." % (ref_label, ref_label), "",
              "- ✅→❌ passed on %s, fails with this version" % ref_label,
              "- ❌→✅ failed on %s, fixed by this version" % ref_label, ""]
    return L


def build_section(lib, failed, total):
    """Top of the report when something does not compile: each compiler error once, on one line, then the full
    messages (folded). failed: {scenario id: build error}."""
    errors = {}  # first error line -> {"text", "files", "ids"}
    for f, e in sorted((lib.get("build_errors") or {}).items()):
        errors.setdefault(e["line"], {"text": e["text"], "files": [], "ids": []})["files"].append(f)
    nlib = len(errors)
    for sid, e in failed.items():
        errors.setdefault(e["line"], {"text": e["text"], "files": [], "ids": []})["ids"].append(sid)
    if not errors:
        return []
    L = ["## Does not compile", ""]
    if failed:
        L.append("**%d of %d tests could not be built**: they did not run, so they say nothing about the behaviour. %s"
                 % (len(failed), total, "The other tests ran normally." if len(failed) < total else "No test ran."))
    else:
        L.append("The tests below do not need the broken file: they ran normally.")
    L.append("")
    for k, (line, e) in enumerate(errors.items()):
        if k == 20:
            L.append("- ... %d more errors" % (len(errors) - k))
            break
        what = ""
        if k < nlib:
            what = "library file" if len(e["files"]) == 1 else "%d library files" % len(e["files"])
        if e["ids"]:
            what += (", " if what else "") + "%d test%s" % (len(e["ids"]), "s" if len(e["ids"]) > 1 else "")
        L.append("- %s (%s)" % (code(line), what))
    L += ["", "<details><summary>Full compiler messages</summary>", ""]
    for e in list(errors.values())[:20]:
        txt = e["text"].splitlines()
        L += ["```"] + [ln.replace("```", "~~~") for ln in txt[:40]] + (["... %d more lines" % (len(txt) - 40)] if len(txt) > 40 else []) + ["```", ""]
    L += ["</details>", ""]
    return L


@functools.lru_cache(None)
def sources():
    """Address of the files of this repository on GitHub, at the version of the tests that ran. The repository of a GitHub
    run can be another one: the library calls library-pr.yml."""
    srv = os.environ.get("GITHUB_SERVER_URL") or "https://github.com"
    repo, sha = os.environ.get("GITHUB_REPOSITORY"), os.environ.get("GITHUB_SHA")
    if os.environ.get("GITHUB_ACTIONS"):
        git = lambda *a: subprocess.run(["git", *a], cwd=os.path.dirname(os.path.abspath(__file__)), capture_output=True, text=True).stdout.strip()
        repo = re.sub(r"^.*github\.com[/:]|\.git$", "", git("remote", "get-url", "origin")) or repo
        sha = git("rev-parse", "HEAD") or sha
    return "%s/%s/blob/%s/" % (srv, repo or "candas-agent/Arduino-FOC-sim", sha or "dev")


def file_link(out, path, line=None):
    """Link to a file of this repository: on GitHub (Actions run) the file at the tested commit, else a relative path."""
    if os.environ.get("GITHUB_SHA"):
        url = sources() + path
    else:
        url = os.path.relpath(os.path.join(os.path.dirname(os.path.dirname(os.path.abspath(__file__))), path), out)
    return url + ("#L%d" % line if line else "")


def anchor(sid):
    return sid.replace("/", "").replace("_", "-").lower()


def write_short(out, meta, scen, results, verdicts, variants_order):
    """report.md: one line per test (example x motor x profile, or a hand-written scenario), the motor / board
    variants in columns (perfect first)."""
    lib = meta["library"]
    nfail = sum(v["status"] == "fail" for v in verdicts.values())
    nknown = sum(v["status"] == "known bug" for v in verdicts.values())
    ndev = sum(v["status"] == "dev fails too" for v in verdicts.values())
    npass = len(scen) - nfail - nknown - ndev
    run = None
    if os.environ.get("GITHUB_RUN_ID"):
        run = "%s/%s/actions/runs/%s" % (os.environ["GITHUB_SERVER_URL"], os.environ["GITHUB_REPOSITORY"],
                                        os.environ["GITHUB_RUN_ID"])
    broken = {s["id"]: results[s["id"]]["build_error"] for s in scen if results[s["id"]].get("build_error")}
    bad = nfail or lib.get("build_errors")
    L = ["# SimpleFOC simulation suite: %s" % ("FAILED, the library does not compile" if lib.get("build_errors") else
                                              "FAILED" if nfail else "passed"), ""]
    L.append("`%s` at `%s`: **%d passed, %d failed%s%s%s** of %d. Reference: %s. Series %s.%s" % (
        lib["label"], library.short(lib["sha"]), npass, nfail, build_count(lib, verdicts.values()), ", %d known bugs" % nknown if nknown else "",
        ", %d fail on the reference too (*ref fails*)" % ndev if ndev else "", len(scen),
        ("`%s` at `%s`" % (meta["reference"]["library"]["label"], meta["reference"]["library"]["sha"][:10]))
        if meta["reference"] else "none", meta["series"], (" [Workflow run](%s)." % run) if run else ""))
    L.append("")
    L += build_section(lib, broken, len(scen))
    if broken or lib.get("build_errors"):
        L += ["## Tests", ""]
    L.append("Each line is a test (sketch / motor / setpoints, defined at the linked YAML line); each column a motor "
             "or board variant ([tests/variants.yaml](%s)): perfect, then imperfect ones. Pass, **FAIL**, "
             "**DOES NOT COMPILE** or *known bug*; each cell links to its measures and plot in [details.md](details.md). "
             "*perfect* = ideal board, motor and sensors (exact current readings, no noise, no delay): a failure "
             "seen only there may not show on a real board. \"Injected\" lists the faults a scenario adds on purpose "
             "(lost or swapped hall edges, late loops, supply drop, load)."
             % file_link(out, "tests/variants.yaml"))
    L.append("")
    used = [m for m in variants_order if any(s["variant"] == m for s in scen)]
    rows = []
    for s in scen:
        s["row"] = s["id"].split("@")[0]
        if s["row"] not in [r for r, _ in rows]:
            rows.append((s["row"], s))
    rank = {"fail": 0, "known bug": 1, "dev fails too": 2, "pass": 3}  # failures first, then known bugs, then passes
    rows.sort(key=lambda r: min(rank[verdicts[s["id"]]["status"]] for s in scen if s["row"] == r[0]))
    by = {(s["row"], s["variant"]): s for s in scen}
    mark = {"pass": "pass", "fail": "**FAIL**", "known bug": "*known bug*", "dev fails too": "*ref fails*"}
    L.append("| Test | What it does | " + " | ".join(used) + " | Why |")
    L.append("|---|---|" + "---|" * len(used) + "---|")
    for row, s0 in rows:
        cells, why = [], []
        for m in used:
            s = by.get((row, m))
            if not s:
                cells.append("")
                continue
            v = verdicts[s["id"]]
            cells.append("[%s](details.md#%s)" % ("**DOES NOT COMPILE**" if v.get("no_build") else mark[v["status"]], anchor(s["id"])))
            if v["status"] != "pass" and not why:  # the first one is enough here; all are in details.md
                why.append(("%s: " % m if m != "perfect" else "") + short_reason(v))
            elif v.get("note") and not why:
                why.append(v["note"])
        f, ln = s0["src"]
        desc = s0.get("summary", "")
        faults = sorted({c[1:].split("=")[0] for _, c in s0.get("commands", []) if c.startswith("!")})
        if faults:
            desc += " (injected: %s)" % ", ".join(faults)
        st = {m: verdicts[by[(row, m)]["id"]]["status"] for m in used if (row, m) in by}
        if len(st) > 1 and not verdicts[s0["id"]].get("no_build") and st.get("perfect") in ("fail", "known bug") and \
                any(v == "pass" for m, v in st.items() if m != "perfect"):
            why.append("not on: " + ", ".join(m for m, v in st.items() if v == "pass"))
        if s0.get("known_bug"):
            desc += " (known bug %s)" % s0["known_bug"].split(":")[0]
        L.append("| [%s](%s) | %s | %s | %s |" % (row, file_link(out, f, ln), desc.replace("|", "/"), " | ".join(cells),
                                                  " ".join("; ".join(why).replace("|", "/").split())))
    # summary at the end: each number links to the list of its scenarios (folded when long)
    cats = [("pass", "Passed", "passed"), ("fail", "Failed", "failed"), ("known bug", "Known bugs", "known-bugs"),
            ("dev fails too", "Fail on the reference too", "fail-on-the-reference-too")]
    ids = {k: sorted(sid for sid, v in verdicts.items() if v["status"] == k) for k, _, _ in cats}
    L.append("")
    L.append("## Summary")
    L.append("")
    L.append("**%s** of %d scenarios: %s." % ("FAILED" if bad else "passed", len(scen), ", ".join(
        "[%d %s](#%s)" % (len(ids[k]), t.lower(), a) for k, t, a in cats)))
    for k, t, a in cats:
        L.append("")
        L.append("## %s" % t)
        L.append("")
        if not ids[k]:
            L.append("None.")
            continue
        items = ["- [%s](details.md#%s)%s" % (sid, anchor(sid), (": " + short_reason(verdicts[sid]))
                                              if k != "pass" else "") for sid in ids[k]]
        if len(items) > 10:
            L += ["<details><summary>%d scenarios</summary>" % len(items), ""] + items + ["", "</details>"]
        else:
            L += items
    txt = "\n".join(L) + "\n"
    # upstream references written owner/repo#N in the YAML files become links (a bare #N would point to this repository)
    txt = re.sub(r"\b(simplefoc/[\w.-]+)#(\d+)", r"[\1#\2](https://github.com/\1/issues/\2)", txt)
    with open(os.path.join(out, "report.md"), "w") as fh:
        fh.write(txt)
    with open(os.path.join(out, "summary.md"), "w") as fh:  # GitHub run page
        fh.write(txt + "\nMeasures and plots: details.md in the artifact of this run.\n")


def write(out, meta, scen, results, verdicts, plots, motors_order=()):
    os.makedirs(os.path.join(out, "plots"), exist_ok=True)
    lines, pictures = [], []
    lib = meta["library"]
    nfail = sum(v["status"] == "fail" for v in verdicts.values())
    nknown = sum(v["status"] == "known bug" for v in verdicts.values())
    lines.append("# SimpleFOC simulation suite: %s" % ("FAILED (%d of %d)" % (nfail, len(scen)) if nfail
                                                     else "all %d passed" % (len(scen) - nknown)) +
                 (", %d known bugs still there" % nknown if nknown else ""))
    lines.append("")
    lines.append("- Library: `%s` at `%s`" % (lib["label"], lib["sha"]))
    r = meta["reference"]
    if r:
        lines.append("- Reference: %s, `%s` at `%s`" % (r["source"], r["library"]["label"], r["library"]["sha"]))
        if r.get("compiler") and r["compiler"] != meta["compiler"]:
            lines.append("- Note: the reference was made with another compiler (%s); small differences are expected"
                         % r["compiler"])
    else:
        lines.append("- Reference: none (health and absolute limits only)")
    lines.append("- Series: %s, filter `%s`; compiler: %s; started %s" % (meta["series"], meta["filter"],
                                                                        meta["compiler"], meta["started"]))
    lines.append("")
    lines += build_section(lib, {s["id"]: results[s["id"]]["build_error"] for s in scen
                                 if results[s["id"]].get("build_error")}, len(scen))
    lines.append("| Scenario | Result | Failed checks | Warnings |")
    lines.append("|---|---|---|---|")
    for s in scen:
        v = verdicts[s["id"]]
        failed = [c["name"] for c in v["checks"] if not c["ok"]]
        warns = [c["name"] for c in v["checks"] if c.get("warn")]
        label = {"pass": "PASS", "fail": "**FAIL**", "known bug": "known bug", "dev fails too": "ref fails too"}[v["status"]]
        if v.get("no_build"):
            label = "**DOES NOT COMPILE**"
        if v.get("note"):
            warns = warns + [v["note"]]
        lines.append("| %s | %s | %s | %s |" % (s["id"], label,
                                                ", ".join(failed[:4]) + (" ..." if len(failed) > 4 else ""),
                                                ", ".join(warns)))
    for title, status in (("Failed checks", "fail"), ("Known bugs still there", "known bug")):
        if not any(v["status"] == status for v in verdicts.values()):
            continue
        lines += ["", "## " + title, ""]
        for s in scen:
            if verdicts[s["id"]]["status"] != status:
                continue
            for c in verdicts[s["id"]]["checks"]:
                if not c["ok"]:
                    lines.append("- `%s` %s: %s" % (s["id"], c["name"], describe(c)))
    lines += ["", "## Scenarios", ""]
    for s in scen:
        a = results[s["id"]]
        v = verdicts[s["id"]]
        lines.append('<a id="%s"></a>' % anchor(s["id"]))
        lines.append("")
        lines.append("### %s (%s)" % (s["id"], v["status"].upper()))
        lines.append("")
        lines.append("Example `%s`, motor `%s`, series %s. Commands: %s" % (
            s["example"], s["motor"], s["series"], ", ".join("%s at %g s" % (c, t) for t, c in s["commands"])))
        if s.get("known_bug"):
            lines.append("")
            lines.append("Known bug (reported, not fixed in the reference version; a failure here does not fail the "
                         "suite): %s" % s["known_bug"])
        if s.get("about"):
            lines.append("")
            lines.append(s["about"])
        lines.append("")
        if "trace" in a and plots != "none" and (plots == "all" or v["status"] != "pass"):
            name = s["id"].replace("/", "__") + ".png"
            if importlib.util.find_spec("matplotlib"):
                pictures.append((os.path.join(out, "plots", name), s, a))
                lines.append("![%s](plots/%s)" % (s["id"], name))
                lines.append("")
        if a["measures"]:
            lines.append("| Phase | Measure | Value |")
            lines.append("|---|---|---|")
            for key, ph in a["measures"].items():
                for name, val in ph["values"].items():
                    lines.append("| %s | %s | %s |" % (key, name, fmt(val)))
            lines.append("")
        for c in v["checks"]:
            if c.get("warn") or ("value" not in c and not c["ok"]):
                lines.append("- %s %s: %s" % ("warning" if c.get("warn") else "FAIL", c["name"], describe(c)))
        lines.append("")
    share.on_all_processors(lambda x: plot(*x), pictures)
    with open(os.path.join(out, "details.md"), "w") as f:
        f.write("\n".join(lines) + "\n")
    write_short(out, meta, scen, results, verdicts, list(motors_order))
    slim = {sid: {k: v for k, v in a.items() if k != "trace"} for sid, a in results.items()}
    with open(os.path.join(out, "results.json"), "w") as f:
        json.dump({"meta": meta, "verdicts": verdicts, "results": slim}, f, indent=1, default=str)
