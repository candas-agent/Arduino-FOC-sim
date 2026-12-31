#!/usr/bin/env python3
"""Tests of the computing time (suite/timing.py, suite/cortexm.py): the cycles of known instructions, dev against itself, and
changes put into a copy of the library. Needs requirements-timing.txt and the network (library and compiler, the first time)."""
import argparse
import os
import shutil
import sys
import tempfile

sys.path.insert(0, os.path.join(os.path.dirname(os.path.dirname(os.path.abspath(__file__))), "suite"))
import cortexm  # noqa: E402
import library  # noqa: E402
import timing  # noqa: E402
from capstone import CS_ARCH_ARM, CS_MODE_MCLASS, CS_MODE_THUMB, Cs  # noqa: E402

bad = []


def check(ok, what):
    print("   %s: %s" % ("PASS" if ok else "FAIL", what), flush=True)
    if not ok:
        bad.append(what)


# instruction, code, cycles on M3, on M4, more when it jumps (Technical Reference Manuals of ARM, table of the instructions)
KNOWN = [("adds r0, r1, r2", "8818", 1, 1, 0), ("ldr r0, [r1]", "0868", 2, 2, 0), ("str r0, [r1]", "0860", 1, 1, 0),
         ("push {r4, r5, lr}", "30b5", 4, 4, 0), ("pop {r4, r5, pc}", "30bd", 4, 4, 2), ("bx lr", "7047", 1, 1, 2),
         ("beq", "00d0", 1, 1, 2), ("bls", "00d9", 1, 1, 2), ("mla r0, r1, r2, r3", "01fb0230", 2, 1, 0), ("umull r0, r1, r2, r3", "a2fb0301", 4, 1, 0),
         ("muls r0, r1, r0", "4843", 1, 1, 0), ("lsls r0, r1, #2", "8800", 1, 1, 0), ("bics r0, r1", "8843", 1, 1, 0),
         ("vadd.f32 s0, s1, s2", "30ee810a", 1, 1, 0), ("vdiv.f32 s0, s1, s2", "80ee810a", 14, 14, 0), ("vldr s0, [r0]", "90ed000a", 2, 2, 0)]


def changed(lib, tmp, name, path, old, new):
    """A copy of the library with one change."""
    d = os.path.join(tmp, name)
    shutil.copytree(lib, d)
    f = os.path.join(d, "src", path)
    with open(f) as fh:
        text = fh.read()
    if text.count(old) != 1:
        raise SystemExit("%s: %r found %d times, adapt this test" % (path, old, text.count(old)))
    with open(f, "w") as fh:
        fh.write(text.replace(old, new))
    return d


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--lib", default="dev")
    lib = library.resolve(ap.parse_args().lib, os.path.join(timing.ROOT, ".cache", "lib"))["path"]
    md = Cs(CS_ARCH_ARM, CS_MODE_THUMB | CS_MODE_MCLASS)
    md.detail = True
    for text, code, m3, m4, jump in KNOWN:
        ins = next(md.disasm(bytes.fromhex(code), 0x08000000))
        got = cortexm.cost(ins, None, False), cortexm.cost(ins, None, True)
        check(got == ((m3, jump), (m4, jump)), "%s (%s %s): %s" % (text, ins.mnemonic, ins.op_str, got))
    with tempfile.TemporaryDirectory() as tmp:
        update = "float LowPassFilter::operator() (float x)\n{"
        libs = [lib, lib,
                changed(lib, tmp, "comment", "common/lowpass_filter.cpp", update, "// a comment\n" + update),
                changed(lib, tmp, "slower", "common/lowpass_filter.cpp", update, update + "\n    volatile float a = x, b = 3.0f; a = a / b; a = a / b;"),
                changed(lib, tmp, "broken", "common/lowpass_filter.cpp", update, update + "\n    not_a_function();")]
        dev, again, comment, slower, broken = timing.measure_all(libs, os.path.join(tmp, "out"))
    check(set(dev) == set(timing.PROCESSORS) and all(len(x["cycles"]) >= 20 and min(c[0] for c in x["cycles"].values()) > 20 for x in dev.values()), "every calculation is measured")
    check(dev == again, "the same library: the same cycles")
    check(comment == dev, "a comment changes nothing")
    v = timing.verdict(slower, dev)
    check(v["word"] == "slower", "two divisions more in the filter are seen: " + timing.in_short(v))
    d = slower["f103"]["cycles"], dev["f103"]["cycles"]
    more = d[0]["loopFOC, foc_current"][0] - d[1]["loopFOC, foc_current"][0]
    check(450 < more < 900, "about four software divisions of 150 to 200 cycles in foc_current without FPU: %.0f cycles" % more)
    check(d[0]["loopFOC, voltage"] == d[1]["loopFOC, voltage"], "nothing in voltage mode, which has no filter")
    check(isinstance(broken, str) and "not_a_function" in broken, "a library that does not compile: %s" % broken)
    print("%d failed" % len(bad) if bad else "all passed")
    return 1 if bad else 0


if __name__ == "__main__":
    sys.exit(main())
