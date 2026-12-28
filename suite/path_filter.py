"""Does a list of changed files touch code the suite compiles? (tests/paths.yaml)

    python3 suite/path_filter.py src/BLDCMotor.cpp src/drivers/hardware_specific/esp32/esp32_mcu.cpp
"""
import os
import re
import sys

import yaml

PATHS = os.path.join(os.path.dirname(os.path.dirname(os.path.abspath(__file__))), "tests", "paths.yaml")


def _rx(glob):
    """Glob with ** (any depth) and * (one path segment) to a regular expression."""
    out = ""
    i = 0
    while i < len(glob):
        if glob.startswith("**/", i):
            out += "(?:.*/)?"
            i += 3
        elif glob.startswith("**", i):
            out += ".*"
            i += 2
        elif glob[i] == "*":
            out += "[^/]*"
            i += 1
        else:
            out += re.escape(glob[i])
            i += 1
    return re.compile(out + r"\Z")


def load(path=PATHS):
    with open(path) as f:
        spec = yaml.safe_load(f)
    return {k: [_rx(g) for g in spec.get(k, [])] for k in ("include", "exclude", "keep", "stm32", "current")}


def relevant(files, spec=None):
    """Files of the list that can change a result."""
    spec = spec or load()
    out = []
    for f in files:
        if any(r.match(f) for r in spec["keep"]) or (any(r.match(f) for r in spec["include"]) and
                                                       not any(r.match(f) for r in spec["exclude"])):
            out.append(f)
    return out


def stm32(files, spec=None):
    """Files of the list that only the targeted tests stm32_* compile."""
    spec = spec or load()
    return [f for f in files if any(r.match(f) for r in spec["stm32"])]


def current(files, spec=None):
    """Files of the list that the current control depends on."""
    spec = spec or load()
    return [f for f in relevant(files, spec) if any(r.match(f) for r in spec["current"])]


if __name__ == "__main__":
    rel = relevant(sys.argv[1:]) + ["%s (targeted tests stm32_*)" % f for f in stm32(sys.argv[1:])]
    print("\n".join(rel) if rel else "no relevant change")
    sys.exit(0 if rel else 1)
