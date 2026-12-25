"""Robot fight scenarios on the simulated power stage: does the battery cut, do the MOSFETs survive?

    python3 fight/fight.py                 # every scenario
    python3 fight/fight.py wheel/wall*     # some of them
    python3 fight/fight.py --list

Result: out/fight/results.csv, one line per run; the traces are in out/fight/<scenario>/. See fight/README.md.
"""
import argparse
import csv
import fnmatch
import os
import subprocess
import sys
from concurrent.futures import ThreadPoolExecutor

import numpy as np

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(HERE)
sys.path.insert(0, os.path.join(ROOT, "suite"))
import build  # noqa: E402
import library  # noqa: E402
import scenarios as S  # noqa: E402  (fight/scenarios.py)


def binaries(lib_spec, jobs):
    cache = os.path.join(ROOT, ".cache", "lib")
    lib = library.resolve(lib_spec, cache)["path"]
    drivers = library.resolve(S.DRIVERS, cache)["path"]
    objs, failed = build.build_library(lib, os.path.join(ROOT, ".cache", "fight"), jobs)
    if failed:
        sys.exit("\n".join(e["text"] for e in failed.values()))
    out = {}
    for name, (sketch, defines) in S.SKETCHES.items():
        exe = os.path.join(ROOT, ".cache", "fight", name)
        err = build.build_example(lib, os.path.join(HERE, "sketches", sketch, sketch + ".ino"), objs, exe,
                                  drivers=drivers, driver_dirs=["encoders/MXLEMMING_observer"], defines=defines)
        if err:
            sys.exit(err)
        out[name] = exe
    return out


def run(name, sc, exe, out):
    d = os.path.join(out, name)
    os.makedirs(d, exist_ok=True)
    cfg = {**S.COMMON, **sc["model"]}
    with open(os.path.join(d, "scenario.cfg"), "w") as f:
        for k, v in cfg.items():
            f.write("%s=%.9g\n" % (k, v))
        f.write("tsim=%g\n" % sc["tsim"])
        for t, line in sc["steps"]:
            f.write("@%g %s\n" % (t, line))
    r = subprocess.run([exe, os.path.join(d, "scenario.cfg"), d], capture_output=True, text=True)
    res = measure(d, sc)
    res["exit"] = r.returncode
    return res


def table(path):
    with open(path) as f:
        head = f.readline().strip().split(",")
    return dict(zip(head, np.loadtxt(path, delimiter=",", skiprows=1, unpack=True)))


def measure(d, sc):
    info = dict(ln.strip().split("=") for ln in open(os.path.join(d, "info.txt")))
    t0 = float(info["t_setup"])
    tr, po = table(os.path.join(d, "trace.csv")), table(os.path.join(d, "power.csv"))
    ev = {e["kind"]: e for e in csv.DictReader(open(os.path.join(d, "events.csv")))}
    k, late = tr["t"] >= t0, tr["t"] >= tr["t"][-1] - 0.2
    after = tr["t"] >= t0 + sc.get("event", 0)
    imax = np.max(np.abs([tr["ia"], tr["ib"], tr["ic"]]), axis=0)
    p = sc["motors"]
    tj = np.max([po["tj_" + x] for x in ("ah", "al", "bh", "bl", "ch", "cl")], axis=0)
    trip = int(po["trip"].max())
    t_trip = po["t"][np.argmax(po["trip"] > 0)] - t0 if trip else float("nan")
    copper = 1.5 * cfg_r(sc) * np.sum((tr["id"][k] ** 2 + tr["iq"][k] ** 2)) * np.median(np.diff(tr["t"]))
    return {"w_before": tr["w"][k & ~after][-1] if (k & ~after).any() else float("nan"), "w_end": tr["w"][late].mean(),
            "w_max": np.abs(tr["w"][k]).max(), "i_peak": imax[k].max(), "i_end": np.hypot(tr["id"], tr["iq"])[late].mean(),
            "ibat_max": po["ibat"][k].max() * p, "ibat_min": po["ibat"][k].min() * p, "vbus_max": po["vbus"][k].max(),
            "vbus_min": po["vbus"][k].min(), "e_brake_J": po["e_brake"].max() * p, "p_brake_W": brake_power(po) * p, "trip": trip, "t_trip": t_trip, "e_av_J": po["e_av"].max(),
            "tj_max": tj[k].max(), "t_sink": po["t_sink"][-1], "copper_J": copper,
            "cuts": int(np.sum(np.diff(tr["en"][k]) < 0)), "off_s": float(np.sum(tr["en"][k] < 0.5) * np.median(np.diff(tr["t"]))) if "en" in tr else 0, "nan": int("nan_duty" in ev or "model_nan" in ev)}


def brake_power(po):
    """Heat of the brake resistor, mean over the worst 50 ms [W]."""
    n = max(1, int(round(0.05 / np.median(np.diff(po["t"])))))
    e = po["e_brake"]
    return np.max(e[n:] - e[:-n]) / 0.05 if len(e) > n else 0


def cfg_r(sc):
    return sc["model"]["R"]


def main():
    a = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    a.add_argument("filter", nargs="?", default="*")
    a.add_argument("--lib", default="dev", help="library version, as for run_tests.sh")
    a.add_argument("--jobs", type=int, default=os.cpu_count())
    a.add_argument("--out", default=os.path.join(ROOT, "out", "fight"))
    a.add_argument("--list", action="store_true")
    o = a.parse_args()
    todo = {n: s for n, s in S.scenarios().items() if fnmatch.fnmatch(n, o.filter)}
    if o.list:
        print("\n".join(todo))
        return
    exe = binaries(o.lib, o.jobs)
    with ThreadPoolExecutor(o.jobs) as ex:
        res = dict(zip(todo, ex.map(lambda n: run(n, todo[n], exe[todo[n]["sketch"]], o.out), todo)))
    path = os.path.join(o.out, "results.csv")
    with open(path, "w", newline="") as f:
        w = csv.writer(f)
        keys = list(next(iter(res.values())))
        w.writerow(["scenario"] + keys)
        for n, r in res.items():
            w.writerow([n] + ["%.4g" % r[k] for k in keys])
            print("%-52s w %6.1f -> %6.1f  I %5.0f A  bat %5.0f/%5.0f A  bus %3.0f..%3.0f V  trip %2d @%5.2f  av %5.2f J  Tj %4.0f  brake %5.0f J %5.0f W  off %.2f s, %d cuts"
                  % (n, r["w_before"], r["w_end"], r["i_peak"], r["ibat_max"], r["ibat_min"], r["vbus_min"], r["vbus_max"],
                     r["trip"], r["t_trip"], r["e_av_J"], r["tj_max"], r["e_brake_J"], r["p_brake_W"], r["off_s"], r["cuts"]) + ("  NaN" if r["nan"] else "")
                  + ("  exit %d" % r["exit"] if r["exit"] else ""))
    print(path)


if __name__ == "__main__":
    main()
