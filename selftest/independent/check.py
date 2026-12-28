"""The motor model against models written by others (needs ngspice).

    python3 selftest/independent/check.py [case...]      the comparison
    python3 selftest/independent/check.py --mutants      it must see each broken model of mutants.yaml

- the inverter, the motor, the bus, the brake resistor and the heating of the MOSFETs: an ngspice circuit (six switches, six
  diodes, three windings with their back-EMF, rotor as a capacitor, thermal resistances and capacities) that gets the same
  duty cycles;
- the low-side current measurement: a shunt under each low side and the filter of its amplifier, in that circuit;
- the hall sensors: their edges against the zero crossings of the voltage that the turning motor gives in that circuit;
- the stepper motor: its equations solved by scipy; on a three phase driver: another circuit.
pins.py does the same for the sensors, seen from the pins.
"""
import os
import shutil
import subprocess
import sys
import tempfile
from concurrent.futures import ThreadPoolExecutor
from math import pi, sqrt

import numpy as np
import yaml
from scipy.integrate import solve_ivp

HERE = os.path.dirname(os.path.abspath(__file__))
MODEL = os.path.join(HERE, "..", "..", "sim", "model")
T, I, W, TH, TE, VB, DUTY, EN, HALL, LOSS, TJ, TS, ADC, Q = 0, 1, 4, 5, 6, 7, 8, 11, 12, 13, 19, 20, 21, 24  # columns of model_run.cpp; the last two: energy missing, energy from the bus and losses
HUB = dict(vbus=26., cbus=0., rsup=0.1, td=0., vf=0.8, rds=0.005, fpwm=16000., R=0.155, L=0.4e-3, kv=17.17, pp=15, J=1e4,
           tc=0., B=0., h5=0., h7=0., dta=0., dsb=0., uq=1., w0=0., n=200, rbrake=0., vbrake=0., vbrake_hyst=0.,
           supply_open=0, shunts=0, tsamp=0., tconv=0., settle=0.3e-6, cj=1e-3, cc=5e-3, cs=0.05, cog=0., ncog=90, ts=0., vs=0.05)
SHUNTS = dict(HUB, w0=20, fpwm=20000., td=0.8e-6, shunts=1, tsamp=0.14e-6, tconv=1.31e-6)
DRONE = dict(HUB, pp=7, R=0.06, L=15e-6, kv=1700., vbus=16.)
# largest current error allowed [% of the peak]
CASES = {
    "driving": (dict(HUB, uq=12, w0=30), 0.5),
    "dead_time": (dict(HUB, uq=4.2, w0=10, td=0.8e-6, n=400), 2.5),
    "dead_time_per_leg": (dict(HUB, uq=4.2, w0=10, td=0.8e-6, dta=0.3e-6, dsb=0.4e-6, n=400), 2.5),
    "harmonics": (dict(HUB, uq=12, w0=30, h5=0.05, h7=0.02), 0.5),
    "starting": (dict(HUB, uq=3, J=5.8e-3, tc=0.17, B=3e-3, td=0.8e-6, n=800), 2.5),
    "drone": (dict(DRONE, uq=7, w0=2000, td=0.3e-6, n=300), 2.5),
    "driver_off": (dict(HUB, uq=14, w0=30, n=60, off=30), 0.5),
    "driver_off_fast": (dict(HUB, uq=13, w0=80, J=5.8e-3, tc=0.17, B=3e-3, n=800, off=2), 2.5),
    "six_steps": (dict(HUB, uq=8, w0=20, six_steps=1, n=300), 2.5),
    "salient": (dict(HUB, uq=12, w0=30, Ld=0.3e-3, Lq=0.5e-3), 0.5),  # inductance that depends on the angle
    "salient_dead_time": (dict(HUB, uq=9, w0=10, Ld=0.3e-3, Lq=0.5e-3, td=0.8e-6, J=5.8e-3, tc=0.17, B=3e-3, n=600), 2.5),
    "cogging": (dict(HUB, uq=3, J=5.8e-3, tc=0.05, B=3e-3, cog=0.3, n=1200), 2.5),
    "held_by_friction": (dict(HUB, uq=0.13, J=5.8e-3, tc=0.1, ts=0.6, vs=0.5, B=3e-3, n=1200), 2.5),  # higher at rest
    "breakaway": (dict(HUB, uq=0.2, J=5.8e-3, tc=0.1, ts=0.6, vs=0.5, B=3e-3, n=1200), 2.5),
    "battery": (dict(HUB, uq=12, w0=30, cbus=1e-3, rsup=0.2, n=400), 1.),
    "brake_resistor": (dict(HUB, uq=10, w0=40, cbus=1e-3, supply_open=1, rbrake=2, vbrake=30, vbrake_hyst=2, n=400), 2.5),
    "low_side_shunts": (dict(SHUNTS, uq=8), 2.5),
    "low_side_shunts_short_time": (dict(SHUNTS, uq=11.9), 2.5),  # some readings too late: as wrong in both
}


def model(exe, c):
    r = subprocess.run([exe] + ["%s=%g" % kv for kv in c.items()], capture_output=True, text=True, check=True)
    return (np.array([[float(x) for x in line.split()] for line in r.stdout.splitlines()]),
            np.array([[float(x) for x in line.split()] for line in r.stderr.splitlines()]).reshape(-1, 2))


def gate(c, rows, x, high):
    """Times [(on, off)] of one switch: carrier of a centre-aligned timer with its dead time."""
    ts = 1 / c["fpwm"]
    dead, shift = c["td"] + (c["dta"] if x == 0 else 0), c["dsb"] if x == 1 else 0
    out = []
    for k, r in enumerate(rows[:-1]):
        if not int(r[EN]) >> x & 1:
            continue
        mid, w = (k + 0.5) * ts, (r[DUTY + x] * ts - shift) / 2  # a timer: off at the duty edge, on a dead time later
        if high:
            part = [(mid - w + dead, mid + w)]
        else:
            part = [(k * ts + (0 if out and out[-1][1] > k * ts - 1e-10 or k == 0 else dead), mid - w), (mid + w + dead, (k + 1) * ts)]
        for s, e in part:
            if e <= s:
                continue
            if out and s - out[-1][1] < 1e-10:
                out[-1][1] = e
            else:
                out.append([s, e])
    return out


def circuit(c, rows, path):
    """The same case in ngspice, at the times of `rows`: {name: values}."""
    psi_w = 1 / (c["kv"] * sqrt(3) * 2 * pi / 60)  # back-EMF of a phase [V s/rad]; kv: rpm per volt of the line-to-line peak
    salient = c.get("Ld", 0) != c.get("Lq", 0)
    end, edge = (len(rows) - 1) / c["fpwm"], 4e-9
    net = ["* " + os.path.basename(path)]
    for x in range(3):
        for high in (1, 0):
            times = gate(c, rows, x, high)
            pts = ["0 %d" % bool(times and times[0][0] == 0)]
            for s, e in times:
                if s > 0:
                    pts += ["%.12g 0" % (s - edge / 2), "%.12g 1" % (s + edge / 2)]
                pts += ["%.12g 1" % (e - edge / 2), "%.12g 0" % (e + edge / 2)]
            net.append("Vg%d%d g%d%d 0 PWL(%s)" % (high, x, high, x, "\n+ ".join(pts)))
        net += ["Vi1%d bus h%d 0" % (x, x), "S1%d h%d p%d g1%d 0 sw" % (x, x, x, x), "Vi0%d p%d l%d 0" % (x, x, x), "S0%d l%d 0 g0%d 0 sw" % (x, x, x),
                "D1%d p%d k%d dd" % (x, x, x), "Vk%d k%d bus %g" % (x, x, c["vf"] - 0.006),
                "D0%d m%d p%d dd" % (x, x, x), "Vm%d 0 m%d %g" % (x, x, c["vf"] - 0.006),
                "Vi%d p%d r%d 0" % (x, x, x)]
        an = "(V(th)-%.12g)" % (x * 2 * pi / 3)
        net += ["Bg%d s%d 0 V=-(sin%s+%g*sin(5*%s)+%g*sin(7*%s))" % (x, x, an, c["h5"], an, c["h7"], an),
                "* winding"]
        if not salient:
            net += ["R%d r%d e%d %g" % (x, x, x, c["R"]), "L%d e%d f%d %g IC=0" % (x, x, x, c["L"]),
                    "Be%d f%d nn V=%.12g*V(w)*V(s%d)" % (x, x, psi_w, x)]
        else:
            net.append("Bw%d r%d 0 I=%s" % (x, x, ["V(ia)", "-V(ia)/2+%.12g*V(ib)" % (sqrt(3) / 2), "-V(ia)/2-%.12g*V(ib)" % (sqrt(3) / 2)][x]))
        # loss of the two MOSFETs of the leg, from the voltage of the leg and the current of the winding (the current of a
        # switch has false peaks of a few ns where the solver changes its state). Its integral, and its heat path:
        # junction, case, heatsink shared by the six (values of sim/model/power.h)
        for h in (1, 0):
            loss = "V(p%d)%s ? %g*abs(I(Vi%d)) : (V(p%d)%s0.5*V(bus) ? %g*I(Vi%d)^2 : 0)" % (
                x, ">V(bus)+0.4" if h else "<-0.4", c["vf"], x, x, ">" if h else "<", c["rds"], x)
            net += ["Bq%d%d 0 q%d%d I=%s" % (h, x, h, x, loss), "Cq%d%d q%d%d 0 1e-4 IC=0" % (h, x, h, x),
                    "Bp%d%d 0 j%d%d I=%s" % (h, x, h, x, loss), "Cj%d%d j%d%d 0 %g IC=25" % (h, x, h, x, c["cj"]),
                    "Rjc%d%d j%d%d c%d%d 0.75" % (h, x, h, x, h, x), "Cc%d%d c%d%d 0 %g IC=25" % (h, x, h, x, c["cc"]),
                    "Rcs%d%d c%d%d sink 1" % (h, x, h, x)]
        # shunt under the low side, amplifier of 1 V/A with its time constant
        net += ["Bs%d a%d 0 V=V(p%d)<0.5*V(bus) ? I(Vi%d) : 0" % (x, x, x, x), "Rf%d a%d o%d 1k" % (x, x, x), "Cf%d o%d 0 %g" % (x, x, c["settle"] / 1e3)]
    net += ["Bqs 0 qs I=%s" % "+".join("(V(p%d)>0.5*V(bus) ? I(Vi%d) : 0)" % (x, x) for x in range(3)), "Cqs qs 0 1e-2 IC=0"]
    net += ["Rnn nn 0 1e8", ".model sw SW(VT=0.5 VH=0.1 RON=%g ROFF=1e7)" % c["rds"], ".model dd D(IS=1e-12 N=0.01 RS=1e-4)"]
    if c["cbus"] > 0:
        net += ["Vs vs 0 %g" % c["vbus"], "Rs vs bus %g" % (1e9 if c["supply_open"] else c["rsup"]),
                "Cb bus 0 %g IC=%g" % (c["cbus"], c["vbus"])]
        if c["rbrake"] > 0:
            net += ["Sb bus rb bus 0 br OFF", "Rb rb 0 %g" % c["rbrake"], ".model br SW(VT=%g VH=%g RON=1e-4 ROFF=1e9)" % (
                c["vbrake"] - c["vbrake_hyst"] / 2, c["vbrake_hyst"] / 2)]
    else:
        net.append("Vs bus 0 %g" % c["vbus"])
    net += ["Csink sink 0 %g IC=25" % c["cs"], "Rsa sink air 3", "Vair air 0 25"]
    te = "%.12g*(%s)" % (psi_w, "+".join("I(Vi%d)*V(s%d)" % (x, x) for x in range(3)))
    if salient:
        # flux linkages in the axes of the stator (x 1e3, voltages of capacitors): their change is u - R i, the currents come
        # from them through the inductances of this angle, the torque is 3/2 pp (flux x current)
        psi, m, d = psi_w / c["pp"], (1 / c["Ld"] + 1 / c["Lq"]) / 2, (1 / c["Ld"] - 1 / c["Lq"]) / 2
        net += ["Bfa 0 fa I=(2*V(r0)-V(r1)-V(r2))/3-%g*V(ia)" % c["R"], "Cfa fa 0 1e-3 IC=%.12g" % (1e3 * psi),
                "Bfb 0 fb I=(V(r1)-V(r2))/%.12g-%g*V(ib)" % (sqrt(3), c["R"]), "Cfb fb 0 1e-3 IC=0",
                "Bxa xa 0 V=V(fa)*1e-3-%.12g*cos(V(th))" % psi, "Bxb xb 0 V=V(fb)*1e-3-%.12g*sin(V(th))" % psi,
                "Bia ia 0 V=(%.12g+%.12g*cos(2*V(th)))*V(xa)+%.12g*sin(2*V(th))*V(xb)" % (m, d, d),
                "Bib ib 0 V=(%.12g-%.12g*cos(2*V(th)))*V(xb)+%.12g*sin(2*V(th))*V(xa)" % (m, d, d)]
        te = "%g*1e-3*(V(fa)*V(ib)-V(fb)*V(ia))" % (1.5 * c["pp"])
    friction = "(%g+%g*exp(-(V(w)/%g)^2))" % (c["tc"], max(0, c["ts"] - c["tc"]) if c["ts"] else 0, c["vs"])
    net += ["Bte te 0 V=%s" % te,
            "Bw 0 w I=V(te)-%s*tanh(V(w)*1000)-%g*V(w)+%g*sin(%g*V(th))" % (friction, c["B"], c["cog"], c["ncog"] / c["pp"]), "Cw w 0 %g IC=%g" % (c["J"], c["w0"]),
            "Bth 0 th I=%d*V(w)" % c["pp"], "Cth th 0 1 IC=%.12g" % rows[0, TH],
            ".options reltol=1e-4 abstol=1e-6 vntol=1e-5 method=gear maxord=2 itl4=100",
            ".tran %.6g %.9g 0 %.6g UIC" % (1 / c["fpwm"] / 50, end, 1 / c["fpwm"] / 100)]
    q = spice(net, ["i(Vi0)", "i(Vi1)", "i(Vi2)", "v(w)", "v(th)", "v(te)", "v(bus)", "v(j10)", "v(sink)"] +
              ["v(q%d%d)" % (h, x) for x in range(3) for h in (1, 0)] + ["v(o0)", "v(o1)", "v(o2)", "v(qs)"], end, path)
    return [np.interp(rows[:, T], q[:, 0], q[:, 2 * k + 1]) for k in range(19)], q


def spice(net, out, end, path):
    """Runs a circuit until `end`: the columns (time, value) of each name of `out`."""
    net = net + [".control", "run", "wrdata %s.txt %s" % (path, " ".join(out)), "quit", ".endc", ".end"]
    with open(path + ".cir", "w") as f:
        f.write("\n".join(net) + "\n")
    r = subprocess.run(["ngspice", "-b", path + ".cir"], capture_output=True, text=True)
    q = np.loadtxt(path + ".txt") if os.path.exists(path + ".txt") else None
    if q is None or q[-1, 0] < 0.999 * end:
        raise RuntimeError("ngspice stopped: " + (r.stdout + r.stderr)[-600:])
    return q


def energy(name, rows):
    """The account of the energy that every run of the test suite checks."""
    part = abs(rows[-1, -2]) / max(rows[-1, -1], 1e-9)
    return part < 0.003, "%s: energy made or lost by the model %.2g %% (limit 0.3)" % (name, 100 * part)


def compare(name, exe, tmp):
    """[(ok, what)] of one case."""
    c, limit = CASES[name]
    rows, edges = model(exe, c)
    s, q = circuit(c, rows, os.path.join(tmp, name))
    out = []

    def check(what, got, want, tol, unit):
        out.append((abs(got - want) <= tol, "%s: %s %.5g, independent model %.5g %s (+- %.2g)" % (name, what, got, want, unit, tol)))
    peak = max(np.abs(np.array(s[:3])).max(), 1e-9)
    err = max(np.abs(rows[:, I + x] - s[x]).max() for x in range(3))
    out.append((err <= limit / 100 * peak, "%s: phase currents, largest difference %.2f %% of %.3g A (limit %g)" % (name, 100 * err / peak, peak, limit)))
    check("speed at the end", rows[-1, W], s[3][-1], 0.005 * abs(s[3][-1]) + 0.01, "rad/s")
    out.append(energy(name, rows))
    if c["cbus"] <= 0:
        check("charge taken from the bus", rows[-1, Q], 1e-2 * s[18][-1], 0.01 * np.abs(1e-2 * s[18]).max(), "As")
    if c["cbus"] > 0:
        tol = 0.02 * np.abs(s[6] - c["vbus"]).max()
        check("mean bus voltage", rows[:, VB].mean(), s[6].mean(), tol, "V")
        check("highest bus voltage", rows[:, VB].max(), s[6].max(), tol, "V")
    total = 1e-4 * sum(s[9 + k][-1] for k in range(6))
    check("energy lost in the MOSFETs", rows[-1, LOSS:LOSS + 6].sum(), total, 0.03 * total, "J")
    check("junction temperature", rows[-1, TJ], s[7][-1], 0.03 * (s[7][-1] - 25) + 0.05, "deg C")
    check("heatsink temperature", rows[-1, TS], s[8][-1], 0.03 * (s[8][-1] - 25) + 0.05, "deg C")
    if c["shunts"]:
        # one conversion after the other from the middle of the time with the low sides on
        at = rows[:-1, T] + np.arange(3)[:, None] * c["tconv"] + c["tsamp"]
        want = np.array([np.interp(at[x], q[:, 0], q[:, 2 * (15 + x) + 1]) for x in range(3)])
        diff = np.abs(rows[1:, ADC:ADC + 3].T - want)
        wrong = np.abs(want - np.array([np.interp(at[x], q[:, 0], q[:, 2 * x + 1]) for x in range(3)])).max()
        out.append((np.percentile(diff, 98) <= 0.02 * peak, "%s: currents read, 98 %% within %.2f A of %.3g A (limit 2 %%); largest reading error in that circuit %.2f A" % (
            name, np.percentile(diff, 98), peak, wrong)))
    if name == "driving":  # hall edges: where the back-EMF between two phases changes sign
        th = lambda t: np.interp(t, q[:, 0], q[:, 9])
        off = max(abs((np.degrees(th(t)) - 30 + 30) % 60 - 30) for t, _ in edges)
        out.append((len(edges) >= 5 and off < 1, "%s: %d hall edges, at most %.2f electrical deg from a zero of the voltage between two phases" % (name, len(edges), off)))
        out.append((all(bin(int(a) ^ int(b)).count("1") == 1 for (_, a), (_, b) in zip(edges, edges[1:])) and
                    not {0, 7} & {int(x) for _, x in edges}, "%s: one hall sensor changes at a time, never 000 or 111" % name))
    return out


def stepper(exe):
    out = []
    for name, more in (("held", dict(ua=0.1, ub=0.05, th0=0.3)), ("coasting", dict(ua=0., ub=0., w0=250., off=0, J=1e-3, B=0., n=500)),
                       ("switched_off", dict(ua=0.15, ub=0.1, th0=0.3, off=200, n=500))):
        c = dict(vbus=24., fpwm=25000., vf=0.8, R=1.5, L=2.8e-3, kt=0.17, det=0.01, J=1e-4, B=1e-3, ua=0., ub=0., w0=0., th0=0., n=1000, off=1e9)
        c.update(more)
        rows, _ = model(exe, dict(c, stepper=1))
        vc = c["vbus"] + 2 * c["vf"]

        def rhs(t, y):
            i, w, e = y[:2], y[2], 50 * y[3]
            emf = np.array([-c["kt"] * w * np.sin(e), c["kt"] * w * np.cos(e)])
            if t < c["off"] / c["fpwm"]:
                u = np.array([c["ua"], c["ub"]]) * c["vbus"]
            else:  # diodes: the current goes back to the bus, a coil without current needs a larger back-EMF
                u = np.where(np.abs(i) > 1e-4, -np.sign(i) * vc, np.clip(emf, -vc, vc))
            di = (u - c["R"] * i - emf) / c["L"]
            te = c["kt"] * (-i[0] * np.sin(e) + i[1] * np.cos(e))
            return [di[0], di[1], (te - c["B"] * w - c["det"] * np.sin(4 * e)) / c["J"], w]
        start = rows[0]
        s = solve_ivp(rhs, (0, rows[-1, 0]), [0, 0, c["w0"], start[4] / 50], t_eval=np.minimum(rows[:, 0], rows[-1, 0]), max_step=1e-6 if c["off"] < 1e9 else 2e-5, rtol=1e-7)
        peak = max(np.abs(s.y[:2]).max(), 1e-3)
        err = max(np.abs(rows[:, 1 + x] - s.y[x]).max() for x in (0, 1))
        out.append((err <= 0.01 * peak + 0.015, "stepper, %s: coil currents, largest difference %.2f %% of %.3g A (limit 1 + 0.015 A)" % (name, 100 * err / peak, peak)))
        out.append(energy("stepper, " + name, rows))
        werr = np.abs(rows[:, 3] - s.y[2]).max()
        out.append((werr <= 0.01 * np.abs(s.y[2]).max(), "stepper, %s: speed, largest difference %.2g of %.3g rad/s" % (name, werr, np.abs(s.y[2]).max())))
    return out


def hybrid(name, exe, tmp):
    """Stepper motor on a three phase driver: coil A between legs A and C, coil B between legs B and C. In ngspice."""
    c = dict(vbus=24., fpwm=25000., vf=0.8, R=1.5, L=2.8e-3, kt=0.17, det=0.01, J=1e-4, B=1e-3, w0=0., th0=0.3, n=500, off=1000)
    c.update(HYBRID[name][0])
    d = c.pop("duty")
    rows, _ = model(exe, dict(c, stepper=1, hybrid=1, ua=d[0] - d[2], ub=d[1] - d[2]))
    ts, end, edge, net = 1 / c["fpwm"], rows[-1, 0], 4e-9, ["* " + name, "Vs bus 0 %g" % c["vbus"]]
    for x in range(3):
        for high in (1, 0):
            pts = ["0 %d" % (not high and c["off"] > 0)]
            for k in range(min(int(c["off"]), int(c["n"]))):
                on, off = (k + 0.5 - d[x] / 2) * ts, (k + 0.5 + d[x] / 2) * ts
                pts += ["%.12g %d" % (on - edge / 2, not high), "%.12g %d" % (on + edge / 2, high),
                        "%.12g %d" % (off - edge / 2, high), "%.12g %d" % (off + edge / 2, not high)]
            if 0 < c["off"] < c["n"]:
                pts += ["%.12g %d" % (c["off"] * ts - edge / 2, not high), "%.12g 0" % (c["off"] * ts + edge / 2)]
            net.append("Vg%d%d g%d%d 0 PWL(%s)" % (high, x, high, x, "\n+ ".join(pts)))
        net += ["S1%d bus p%d g1%d 0 sw" % (x, x, x), "S0%d p%d 0 g0%d 0 sw" % (x, x, x),
                "D1%d p%d k%d dd" % (x, x, x), "Vk%d k%d bus %g" % (x, x, c["vf"] - 0.006),
                "D0%d m%d p%d dd" % (x, x, x), "Vm%d 0 m%d %g" % (x, x, c["vf"] - 0.006)]
    for x, emf in ((0, "-%g*V(w)*sin(V(th))"), (1, "%g*V(w)*cos(V(th))")):
        net += ["Vi%d p%d a%d 0" % (x, x, x), "R%d a%d b%d %g" % (x, x, x, c["R"]), "L%d b%d c%d %g IC=0" % (x, x, x, c["L"]),
                "Be%d c%d p2 V=%s" % (x, x, emf % c["kt"])]
    net += [".model sw SW(VT=0.5 VH=0.1 RON=1e-3 ROFF=1e7)", ".model dd D(IS=1e-12 N=0.01 RS=1e-4)",
            "Bw 0 w I=%g*(I(Vi1)*cos(V(th))-I(Vi0)*sin(V(th)))-%g*V(w)-%g*sin(4*V(th))" % (c["kt"], c["B"], c["det"]),
            "Cw w 0 %g IC=%g" % (c["J"], c["w0"]), "Bth 0 th I=50*V(w)", "Cth th 0 1 IC=%.12g" % rows[0, 4],
            ".options reltol=1e-4 abstol=1e-6 vntol=1e-5 method=gear maxord=2 itl4=100",
            ".tran %.6g %.9g 0 %.6g UIC" % (ts / 50, end, ts / 100)]
    q = spice(net, ["i(Vi0)", "i(Vi1)", "v(w)"], end, os.path.join(tmp, name))
    s = [np.interp(rows[:, 0], q[:, 0], q[:, 2 * k + 1]) for k in range(3)]
    peak, limit = max(np.abs(s[:2]).max(), 1e-3), HYBRID[name][1]
    err = max(np.abs(rows[:, 1 + x] - s[x]).max() for x in (0, 1))
    return [(err <= limit / 100 * peak, "%s: coil currents, largest difference %.2f %% of %.3g A (limit %g)" % (name, 100 * err / peak, peak, limit)),
            (np.abs(rows[:, 3] - s[2]).max() <= 0.01 * np.abs(s[2]).max() + 0.01, "%s: speed, largest difference %.2g of %.3g rad/s" % (
                name, np.abs(rows[:, 3] - s[2]).max(), np.abs(s[2]).max())), energy(name, rows)]


HYBRID = {
    "hybrid_held": (dict(duty=(0.6, 0.55, 0.45)), 2),
    "hybrid_turning": (dict(duty=(0.6, 0.45, 0.5), w0=20.), 2),
    "hybrid_switched_off": (dict(duty=(0.62, 0.42, 0.5), th0=0.3, off=250), 2),
    "hybrid_switched_off_same_sign": (dict(duty=(0.6, 0.58, 0.45), th0=0.3, off=250), 2),
    "hybrid_coasting": (dict(duty=(0, 0, 0), off=0, w0=250., J=1e-3, B=0., hdiv=64), 2),
}


def build(source, exe):
    subprocess.run([os.environ.get("CXX", "g++"), "-O2", "-std=c++17", "-I", source, os.path.join(HERE, "model_run.cpp"),
                    os.path.join(source, "plant.cpp"), os.path.join(source, "stepper.cpp"), "-o", exe], check=True)
    return exe


def broken(m, tmp):
    """[(ok, what)] of one broken model."""
    d = os.path.join(tmp, m["name"])
    shutil.copytree(MODEL, d)
    path = os.path.join(d, m["file"])
    with open(path) as f:
        text = f.read()
    if text.count(m["old"]) != 1:
        return [(False, "%s: the text to change is not found once in %s" % (m["name"], m["file"]))]
    with open(path, "w") as f:
        f.write(text.replace(m["old"], m["new"]))
    failed = [what for ok, what in (hybrid if m["case"] in HYBRID else compare)(m["case"], build(d, os.path.join(d, "model_run")), d) if not ok]
    by_energy = [w for w in failed if "energy made or lost" in w]
    out = [(len(failed) > len(by_energy), "broken model %s is seen: %s" % (m["name"], (failed or ["no"])[0]))]
    if m.get("energy"):
        out.append((bool(by_energy), "broken model %s is seen by the balance of the energy" % m["name"]))
    return out


def main():
    args = sys.argv[1:]
    fails = 0
    with tempfile.TemporaryDirectory() as tmp, ThreadPoolExecutor(os.cpu_count()) as pool:
        if args == ["--mutants"]:
            with open(os.path.join(HERE, "mutants.yaml")) as f:
                jobs = [pool.submit(broken, m, tmp) for m in yaml.safe_load(f)["mutants"]]
        else:
            exe = build(MODEL, os.path.join(tmp, "model_run"))
            jobs = [pool.submit(hybrid if n in HYBRID else compare, n, exe, tmp) for n in args or list(CASES) + list(HYBRID)] + ([] if args else [pool.submit(stepper, exe)])
        for j in jobs:
            for ok, what in j.result():
                print("%s  %s" % ("PASS" if ok else "FAIL", what), flush=True)
                fails += not ok
    print("independent models: %s" % ("%d FAILED" % fails if fails else "all passed"))
    return 1 if fails else 0


if __name__ == "__main__":
    sys.exit(main())
