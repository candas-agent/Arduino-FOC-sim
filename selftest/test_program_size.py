#!/usr/bin/env python3
"""Tests of the size of the programs (suite/program_size.py) with the real compilers: changes of the library whose effect is known."""
import argparse
import os
import shutil
import sys
import tempfile

sys.path.insert(0, os.path.join(os.path.dirname(os.path.dirname(os.path.abspath(__file__))), "suite"))
import library  # noqa: E402
import program_size as ps  # noqa: E402

CHANGES = {"unused": "\nint size_test_unused(int x) { return x * 3; }\n",
           "used": '\n__attribute__((used, constructor)) static void size_test() { static volatile char big[200]; for (int i = 0; i < 200; i++) big[i] = (char)i; }\n',
           "broken": "\nint size_test_broken = nothing;\n"}


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--lib", default="dev")
    args = ap.parse_args()
    lib, bad = library.resolve(args.lib, os.path.join(ps.CACHE, "lib"))["path"], []

    def check(ok, what):
        print("   %s: %s" % ("PASS" if ok else "FAIL", what))
        bad.extend([] if ok else [what])

    dev = ps.measure(lib)
    print("\n".join(ps.table(dev)))
    for b, x in dev.items():
        check(all(10000 < p.get("flash", 0) < 100000 and p["ram"] > 500 for p in x.values()), "%s: every program is measured" % b)
    with tempfile.TemporaryDirectory() as d:
        v = {}
        for name, code in CHANGES.items():
            copy = os.path.join(d, name)
            shutil.copytree(os.path.join(lib, "src"), os.path.join(copy, "src"))
            with open(os.path.join(copy, "src", "BLDCMotor.cpp"), "a") as f:
                f.write(code)
            new = ps.measure(copy)
            v[name] = ps.verdict(new, dev)
            print("%s: %s" % (name, "; ".join(ps.say(v[name]))))
            if name == "used":
                check(all(new[b][p]["ram"] - dev[b][p]["ram"] in range(200, 209) for b in dev for p in ("open_loop", "encoder")), "200 bytes of variables are seen in the RAM")
    check(ps.same(v["unused"]), "a function that nobody calls changes nothing, nor does the folder of the library")
    check(all(x["most"] >= 16 for x in v["used"].values()), "a function that runs is seen in the flash")
    check(all(x["broken"] == len(dev[b]) for b, x in v["broken"].items()) and "BLDCMotor.cpp" in new["f103"]["encoder"]["why"], "a version that does not compile: said, with the reason: %s" % new["f103"]["encoder"]["why"])
    print("\nsize of the programs: %s" % ("FAILED: " + ", ".join(bad) if bad else "all passed"))
    return 1 if bad else 0


if __name__ == "__main__":
    sys.exit(main())
