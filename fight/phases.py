"""What each moment of the whole fight does to the board: python3 fight/phases.py [out/fight]

Reads the runs wheel/whole/* of fight.py. A MOSFET counts as destroyed above 0.18 J in breakdown or 175 C at the junction,
a board as reset below 12 V on the bus (assumed);
the simulation goes on as if it had survived, so the later lines say what would have happened next.
"""
import glob
import os
import sys

import numpy as np

import fight
from scenarios import FIGHT

E_AV, TJ, V_MIN = 0.18, 175, 12  # V_MIN: assumed, the supply of the electronics stops below


def main():
    root = sys.argv[1] if len(sys.argv) > 1 else os.path.join(fight.ROOT, "out", "fight")
    for d in sorted(glob.glob(os.path.join(root, "wheel", "whole", "*", "*", "*"))):
        t0 = float(dict(ln.strip().split("=") for ln in open(os.path.join(d, "info.txt")))["t_setup"])
        tr, po = fight.table(os.path.join(d, "trace.csv")), fight.table(os.path.join(d, "power.csv"))
        imax = np.max(np.abs([tr["ia"], tr["ib"], tr["ic"]]), axis=0)
        tj = np.max([po[k] for k in po if k.startswith("tj_")], axis=0)
        print("\n" + os.path.relpath(d, root))
        for (a, name, _), b in zip(FIGHT, [f[0] for f in FIGHT[1:]] + [1e9]):
            k, q = (tr["t"] - t0 >= a) & (tr["t"] - t0 < b), (po["t"] - t0 >= a) & (po["t"] - t0 < b)
            if not k.any() or not q.any():
                continue
            e = po["e_av"][q].max() - po["e_av"][q][0]
            print("  %5.1f s  %-42s bus %3.0f..%3.0f V  I %4.0f A  battery %4.0f/%4.0f A  Tj %4.0f C  breakdown %6.2f J  off %.2f s  w end %5.1f%s%s%s"
                  % (a, name, po["vbus"][q].min(), po["vbus"][q].max(), imax[k].max(), 2 * po["ibat"][q].max(), 2 * po["ibat"][q].min(),
                     tj[q].max(), e, np.sum(tr["en"][k] < 0.5) * np.median(np.diff(tr["t"])), tr["w"][k][-1],
                     "  DESTROYED" if e > E_AV or tj[q].max() > TJ else "",
                     "  board resets" if po["vbus"][q].min() < V_MIN else "",
                     "  battery cut" if po["trip"][q][-1] > po["trip"][q][0] or (po["trip"][q][0] > 0) else ""))


if __name__ == "__main__":
    main()
