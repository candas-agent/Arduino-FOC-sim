#!/usr/bin/env python3
"""The Arduino cores the simulated processors use, and the newer ones published since (docs/frameworks.md).

    python3 suite/frameworks.py           # exit code 1 when one of them has a release that was not looked at yet
"""
import re
import subprocess
import sys

import esp32core
import gd32core
import stm32core

# name, repository, versions played, last release looked at, what is done with it
FRAMEWORKS = [
    ("STM32", stm32core.REPO, ", ".join(stm32core.CORES), "3.1.0", "its code runs on the simulated STM32"),
    ("ESP32", "https://github.com/espressif/arduino-esp32", "3.3 (ESP-IDF %s)" % esp32core.TAG, "3.3.13", "the PWM drivers of ESP-IDF run on the simulated ESP32"),
    ("AVR (Uno, Mega)", "https://github.com/arduino/ArduinoCore-avr", "1.8.6", "1.8.8", "the whole program runs in an emulator"),
    ("GD32", gd32core.REPO, gd32core.SHA[:12], None, "its code runs on the simulated GD32F130; it has no release"),
]


def releases(repo):
    """Tags that are numbers only (3.1.0), in order: no trial version."""
    out = subprocess.run(["git", "ls-remote", "--tags", "--refs", repo], capture_output=True, text=True, timeout=60, check=True).stdout
    return sorted(tuple(map(int, t.split("."))) for t in re.findall(r"refs/tags/v?(\d{1,2}(?:\.\d+)+)$", out, flags=re.M))


def main():
    new = False
    print("| Core | Played | Last release looked at | Last release |\n|---|---|---|---|")
    for name, repo, played, seen, _ in FRAMEWORKS:
        last = releases(repo) if seen else []
        newer = [v for v in last if v > tuple(map(int, seen.split(".")))] if seen else []
        new = new or bool(newer)
        print("| [%s](%s) | %s | %s | %s |" % (name, repo, played, seen or "", ("**%s: new**" if newer else "%s") % ".".join(map(str, last[-1])) if last else "none"))
    if new:
        print("\nA new release: see docs/frameworks.md.")
    return 1 if new else 0


if __name__ == "__main__":
    sys.exit(main())
