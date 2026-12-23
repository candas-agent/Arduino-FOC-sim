"""Trial: plays the runs of trial/runs.txt with one inertia, with or without fused multiply-add, and prints every measure."""
import base64, json, lzma, os, sys
ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, os.path.join(ROOT, "suite"))
import build, phased
if os.environ["FUSED"] == "yes":
    build.ARCH_FLAGS["stm32"] = build.ARCH_FLAGS["stm32"] + ["-ffp-contract=fast"]
def dump(out, lib, scen, results, *a, **k):
    d = {}
    for s in scen:
        r, v = results[s["id"]]
        d[s["id"]] = {"m": {n: x["values"] for n, x in r["measures"].items()},
                      "bad": [[c.get("phase"), c["name"], c.get("kind"), c.get("value"), c.get("limit"), c.get("detail")] for c in v["checks"] if not c["ok"]]}
    b = base64.b64encode(lzma.compress(json.dumps({"fused": os.environ["FUSED"], "inertia": os.environ["INERTIA"], "runs": d}).encode())).decode()
    for i in range(0, len(b), 4000):
        print("STUDY", b[i:i + 4000])
phased.write_report = dump
runs = ",".join(open(os.path.join(ROOT, "trial", "runs.txt")).read().split())
sys.argv = ["phased.py", "--build", "stm32", "--lib", os.environ["LIB"], "--filter", runs, "--inertia", os.environ["INERTIA"], "--no-reference", "--keep-going", "--no-continue"]
phased.main()
