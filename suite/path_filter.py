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
    return dict({k: [_rx(g) for g in spec.get(k, [])] for k in ("include", "exclude", "keep", "stm32", "stm32_shared", "avr", "esp32", "utils", "current")},
                stm32_boards=[(b, _rx(g)) for b, g in (spec.get("stm32_boards") or {}).items()])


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
    """Files of the list that only the tests of the simulated STM32 compile."""
    spec = spec or load()
    return [f for f in files if any(r.match(f) for r in spec["stm32"])]


def avr(files, spec=None):
    """Files of the list that only the tests of the Arduino Uno and Mega compile."""
    spec = spec or load()
    return [f for f in files if any(r.match(f) for r in spec["avr"])]


def esp32(files, spec=None):
    """Files of the list that only the tests of the simulated ESP32 compile."""
    spec = spec or load()
    return [f for f in files if any(r.match(f) for r in spec["esp32"])]


def utils(files, spec=None):
    """Files of the list that only the tests of the utility examples play."""
    spec = spec or load()
    return [f for f in files if any(r.match(f) for r in spec["utils"])]


def stm32_boards(files, spec=None):
    """The simulated STM32 whose own code changes (`stm32_boards`), and "shared" when it is the code common to all of them, or
    the classes that call it (`stm32_shared`). "espressif": the simulated ESP32, for its own code and for these classes."""
    spec = spec or load()
    found = {next((b for b, r in spec["stm32_boards"] if r.match(f)), "shared") for f in stm32(files, spec)}
    classes = any(r.match(f) for f in files for r in spec["stm32_shared"])
    if classes:
        found.add("shared")
    if classes or esp32(files, spec):
        found.add("espressif")
    return [b for b in ["shared"] + [b for b, _ in spec["stm32_boards"]] + ["espressif"] if b in found]


def current(files, spec=None):
    """Files of the list that the current control depends on."""
    spec = spec or load()
    return [f for f in relevant(files, spec) if any(r.match(f) for r in spec["current"])]


if __name__ == "__main__":
    rel = relevant(sys.argv[1:]) + ["%s (tests of the simulated STM32)" % f for f in stm32(sys.argv[1:])] + \
        ["%s (tests of the Arduino Uno and Mega)" % f for f in avr(sys.argv[1:])] + \
        ["%s (tests of the simulated ESP32)" % f for f in esp32(sys.argv[1:])] + \
        ["%s (tests of the utility examples)" % f for f in utils(sys.argv[1:])]
    print("\n".join(rel) if rel else "no relevant change")
    sys.exit(0 if rel else 1)
