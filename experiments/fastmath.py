#!/usr/bin/env python3
"""Current loop of the library against lighter calculations (foc-testbench src/fastmath) on the hub motor of the bench.

  python3 experiments/fastmath.py --lib ../Arduino-FOC [--times 213,134,97,62.5,62.5]
"""
import argparse, csv, json, math, os, subprocess, sys
from concurrent.futures import ThreadPoolExecutor
ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, os.path.join(ROOT, "suite"))
import build  # noqa: E402

KINDS = ["dev", "float", "bits", "int", "int+hall"]
HUB = {"pp": 15, "R": 0.155, "L": 0.40e-3, "kv": 17.17, "J": 5.8e-3, "tc": 0.17, "B": 3e-3, "vbus": 26}
BOARD = {"pin_en": 8, "pin_hall_a": 2, "pin_hall_b": 3, "pin_hall_c": 4, "pin_cs_a": 14, "pin_cs_b": 15, "pwm": 16000,
         "cs_gain": 0.027, "cs_mid": 1.65, "cs_vref": 3.3, "micros_us": 0.05, "model_div": 24, "rec_dt": 1e-4}
NOISE = {"cs_noise": 0.063, "hjit": 1}


def run(exe, out, name, cfg):
    d = os.path.join(out, name)
    os.makedirs(d, exist_ok=True)
    with open(os.path.join(d, "run.cfg"), "w") as f:
        f.write("".join("%s=%r\n" % kv for kv in {**HUB, **BOARD, **cfg}.items()))
    r = subprocess.run([exe, os.path.join(d, "run.cfg"), d])
    log = open(os.path.join(d, "serial.log")).read()
    if r.returncode or "RANGE" in log:
        return None
    ev = open(os.path.join(d, "events.csv")).read().splitlines()[1:]
    t0 = float(next(ln for ln in open(os.path.join(d, "info.txt")) if ln.startswith("t_setup")).split("=")[1])
    rows = [[float(x) for x in ln] for ln in list(csv.reader(open(os.path.join(d, "trace.csv"))))[1:]]
    return {"ev": ev, "rows": [(r[0] - t0, r[1], r[3], r[4]) for r in rows if r[0] >= t0]}  # t, w, id, iq


def ms(x):
    m = sum(x) / len(x)
    return m, math.sqrt(sum((v - m) ** 2 for v in x) / len(x))


def current(r):
    a = [q for q in r["rows"] if q[0] > r["rows"][-1][0] - 0.3]
    (d, sd), (q, sq) = ms([x[2] for x in a]), ms([x[3] for x in a])
    tpa = q / math.sqrt(sum(x[2] ** 2 + x[3] ** 2 for x in a) / len(a))
    step = [x for x in r["rows"] if x[0] >= 0.3]
    i0 = ms([x[3] for x in r["rows"] if 0.2 < x[0] < 0.3])[0]
    t90 = next((x[0] - 0.3 for x in step if x[3] > i0 + 0.9 * (q - i0)), float("nan"))
    return {"iq": q, "id": d, "sq": sq, "sd": sd, "tpa": 100 * tpa, "t90": 1e3 * t90, "over": 100 * (max(x[3] for x in step) - q) / (q - i0)}


def speed(r):
    a = [x for x in r["rows"] if x[0] > r["rows"][-1][0] - 1.5]
    (w, sw), (q, sq) = ms([x[1] for x in a]), ms([x[3] for x in a])
    return {"w": w, "sw": sw, "iq": q, "sq": sq}


def main():
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    p.add_argument("--lib", required=True)
    p.add_argument("--out", default=os.path.join(ROOT, "out", "fastmath"))
    p.add_argument("--times", help="loop time of each kind [us], comma separated: second comparison, each at its own pace")
    p.add_argument("--same", type=float, default=440, help="loop time of the first comparison [us]")
    a = p.parse_args()
    out = os.path.abspath(a.out)
    os.makedirs(out, exist_ok=True)
    lib = os.path.abspath(a.lib)
    objs, failed = build.build_library(lib, out, os.cpu_count())
    if failed:
        sys.exit(json.dumps(failed, indent=1))
    exe = os.path.join(out, "fastmath")
    err = build.build_example(lib, os.path.join(ROOT, "sketches", "fastmath", "fastmath.ino"), objs, exe)
    if err:
        sys.exit(err)
    times = [float(x) for x in a.times.split(",")] if a.times else None
    jobs = {}
    for tag, tt in [("same", [a.same] * 5)] + ([("own", times)] if times else []):
        for k, kn in enumerate(KINDS):
            for sensor in ("ideal", "hall"):
                if kn == "int+hall" and sensor == "ideal":
                    continue
                c = {"kind": k, "sensor": int(sensor == "hall"), "loop_us": tt[k]}
                for w in (1, 10, 25, 40):
                    for nz in (0, 1):
                        jobs[f"{tag}|cur|{sensor}|{'noise' if nz else 'clean'}|w{w}|{kn}"] = {**c, **(NOISE if nz else {}), "w": w, "tsim": 0.9}
                if sensor == "hall":
                    for w in (2, 5, 20):
                        jobs[f"{tag}|spd|hall|noise|w{w}|{kn}"] = {**c, **NOISE, "mode": 1, "w": w, "tsim": 4, "rec_dt": 1e-3}
                if tag == "own" and sensor == "ideal":
                    for bw in (100, 200, 400, 800, 1200):
                        jobs[f"own|bw{bw}|ideal|clean|w10|{kn}"] = {**c, "w": 10, "bw": bw, "tsim": 0.6}
    with ThreadPoolExecutor(os.cpu_count()) as ex:
        fut = {n: ex.submit(run, exe, out, n.replace("|", "_"), c) for n, c in jobs.items()}
        res = {n: f.result() for n, f in fut.items()}
    table = {}
    for n, r in sorted(res.items(), key=lambda x: (x[0].rsplit("|", 1)[0], KINDS.index(x[0].rsplit("|", 1)[1]))):
        m = None if r is None else speed(r) if "|spd|" in n else current(r)
        table[n] = m
        print("%-38s" % n, "FAILED" if m is None else "  ".join("%s %8.4f" % kv for kv in m.items()), " ".join((r or {}).get("ev", [])))
    json.dump(table, open(os.path.join(out, "table.json"), "w"), indent=1)


if __name__ == "__main__":
    main()
