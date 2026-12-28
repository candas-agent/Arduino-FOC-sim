"""The simulated sensors, seen from the pins, against the formulas of their data sheets (python3 selftest/independent/pins.py).

The sketch pins/pins.ino prints what it reads on the pins and buses, without the sensor classes of the library, and the true
state of the motor. This program computes what a real chip gives for this state.

- magnetic sensors: AS5147 (SPI frame, parity), AS5600 / AS5048B / MT6701 (I2C registers, time on the bus), analog output,
  PWM output of the AS5600;
- encoder: number and order of the edges, place and width of the index, mounted the other way round, off-centre magnet;
- current measurement: gain, zero, wrong gain and zero of one phase, inverted amplifier, noise, rounding, limits of the ADC;
- hall sensors: place of each edge in both directions with placement errors, duty errors, hysteresis and jitter.
"""
import os
import re
import subprocess
import sys
import tempfile

import numpy as np

import check

ROOT = os.path.join(check.HERE, "..", "..")
sys.path.insert(0, os.path.join(ROOT, "suite"))
import build  # noqa: E402
import library  # noqa: E402

results = []


def test(ok, what):
    results.append(bool(ok))
    print("%s  %s" % ("PASS" if ok else "FAIL", what), flush=True)


def play(exe, tmp, **cfg):
    with open(os.path.join(tmp, "scenario.cfg"), "w") as f:
        f.write("".join("%s=%r\n" % kv for kv in cfg.items()))
    subprocess.run([exe, os.path.join(tmp, "scenario.cfg"), tmp], capture_output=True, timeout=120)
    with open(os.path.join(tmp, "serial.log")) as f:
        rows = re.findall(r"^(.*) ROW\r?$", f.read(), re.M)
    return np.array([[float(x) for x in r.split()] for r in rows])


def apart(a, b, n):
    """Largest distance between two positions on a circle of n steps."""
    return np.abs((np.asarray(a) - np.asarray(b) + n / 2) % n - n / 2).max()


def magnets(exe, tmp):
    for chip, name, bits, value in (
            (1, "AS5600", 12, lambda v: v & 0x0FFF),                       # 11:8 in the first register, 7:0 in the second
            (2, "AS5048B", 14, lambda v: (v >> 8) << 6 | (v & 0x3F)),      # 13:6, then 5:0
            (3, "MT6701", 14, lambda v: v >> 2)):                          # 13:6, then 5:0 in the upper bits
        r = play(exe, tmp, group=0, i2c_chip=chip, pin_mag_analog=17, pin_mag_pwm=30)
        turn = r[:, 0] % 1
        err = apart(value(r[:, 2].astype(int)), np.floor(turn * 2 ** bits), 2 ** bits)
        test(err <= 1, "%s on I2C: %d angles, at most %d step of %d away" % (name, len(r), err, 2 ** bits))
        # start, address, register, start again, address, 2 bytes, stop: 5 bytes of 9 clocks and 3 more, at 400 kHz
        test(np.abs(r[:, 3] - 48 / 0.4).max() <= 3, "%s on I2C: a reading takes %.0f us at 400 kHz, bus standard 120" % (name, np.median(r[:, 3])))
    spi = r[:, 1].astype(int)
    test(all(bin(v).count("1") % 2 == 0 and not v & 0x4000 for v in spi), "AS5147 on SPI: even parity over the 16 bits, no error flag")
    err = apart(spi & 0x3FFF, np.floor(turn * 2 ** 14), 2 ** 14)
    test(err <= 1, "AS5147 on SPI: at most %d step of 16384 away" % err)
    err = np.abs(r[:, 4] - (14 + turn * (1020 - 14))).max()
    test(err <= 0.51, "analog output: at most %.2f counts away" % err)
    # AS5600: 128 clocks high, 4096 clocks for the turn, 127 or 128 clocks low, 920 Hz
    err = np.abs(r[:, 5] - (128 + turn * 4096) / 4351 / 920 * 1e6).max()
    test(err <= 1.1, "PWM output: pulse at most %.2f us away (one step: 0.25 us, pulseIn: 1 us)" % err)


def turning(exe, tmp):
    for name, more, sign in (("encoder", {}, 1), ("encoder the other way round", {"sensor_rev": 1}, -1)):
        r = play(exe, tmp, group=1, pp=7, ppr=500, vbus=12, R=2.0, L=1e-3, kv=200, J=2e-5, B=1e-4, tc=0.001, enc_index=0.3, mag_offset=0.13,
                 mag_ecc=0.05, mag_ecc_ph=0.7, pin_enc_a=2, pin_enc_b=3, pin_enc_i=4, pin_hall_a=5, pin_hall_b=6, pin_hall_c=7, **more)
        th, step = r[:, 0], 2 * np.pi / 2000
        start = th[0] - 0  # power-up: the motor has not moved yet in the first row
        test(np.ptp(th) > 2 * 2 * np.pi, "%s: the motor turns %.2f turns" % (name, np.ptp(th) / 2 / np.pi))
        err = np.abs(r[:, 1] - sign * (th - start) / step).max()
        test(err <= 1.1 and r[-1, 2] == 0, "%s: at most %.2f counts away, %d wrong transitions" % (name, err, r[-1, 2]))
        k = len(r) * 32 // 90 - 5  # the last pulse of the index going forward (count 600, one line = 4 counts long)
        for what, x, at in (("rises", r[k, 3], 600), ("falls", r[k, 4], 604)):
            d = apart((x - start) / step, at, 2000)
            test(d <= 1.1, "%s: the index %s %.2f counts away from its place" % (name, what, d))
        turn = (sign * (th + 0.05 * np.sin(th + 0.7)) / 2 / np.pi + 0.13) % 1
        err = apart(r[:, 5].astype(int) & 0x3FFF, np.floor(turn * 2 ** 14), 2 ** 14)
        test(err <= 1, "%s: magnetic sensor, off-centre magnet: at most %d step of 16384 away" % (name, err))


def currents(exe, tmp):
    base = dict(group=2, pp=7, vbus=24, R=2.0, L=1e-3, kv=200, pin_cs_a=14, pin_cs_b=15, pin_cs_c=16, cs_vref=3.3, cs_mid=1.65, cs_gain=0.4)
    # (phase: gain, zero [A]); zero of the amplifier of B away by 50 mV
    wrong = dict(cs_gain_err=0.05, cs_off=0.1, cs_inv_b=1, cs_zero_b=0.05)
    for name, bits, more, gain, zero in (
            ("ADC of 12 bits", 12, {}, (1, 1, 1), (0, 0, 0)),
            ("ADC of 10 bits", 10, {}, (1, 1, 1), (0, 0, 0)),
            ("faulty amplifiers", 12, wrong, (1.05, -1, 1), (0.1, 0.05 / 0.4, 0))):
        r = play(exe, tmp, **dict(base, cs_bits=bits, **more))
        volts = 1.65 + 0.4 * (r[:, :3] * gain + zero)
        want = np.clip(volts / 3.3 * 2 ** bits, 0, 2 ** bits - 1)
        err = np.abs(r[:, 3:] - want).max()
        test(err <= 0.51, "%s: readings at most %.2f counts away, currents up to %.1f A" % (name, err, np.abs(r[:, :3]).max()))
        test((r[:, 3:] == 0).any() and (r[:, 3:] == 2 ** bits - 1).any(), "%s: readings stop at 0 and at %d" % (name, 2 ** bits - 1))
    r = play(exe, tmp, **dict(base, cs_bits=16, cs_noise=0.03))[:10000]  # the last step goes over the range
    noise = (r[:, 3:] / 2 ** 16 * 3.3 - 1.65) / 0.4 - r[:, :3]
    test(np.abs(noise.std(axis=0) - 0.03).max() < 0.0015 and np.abs(noise.mean(axis=0)).max() < 0.0012,
         "noise of 30 mA: %s mA, mean %s mA" % (np.round(1e3 * noise.std(axis=0), 1), np.round(1e3 * noise.mean(axis=0), 1)))
    inside = [np.mean(np.abs(noise) < k * 0.03) for k in (1, 2, 3)]
    test(np.abs(np.array(inside) - (0.6827, 0.9545, 0.9973)).max() < 0.012, "noise: %.1f, %.1f, %.1f %% within 1, 2, 3 sigma (normal law 68.3, 95.4, 99.7)" % tuple(100 * x for x in inside))
    test(np.abs(np.corrcoef(noise.T) - np.eye(3)).max() < 0.04, "noise: the three phases do not depend on each other")
    test(max(abs(np.corrcoef(n[:-1], n[1:])[0, 1]) for n in noise.T) < 0.04, "noise: a reading does not depend on the one before")


def halls(exe):
    err = dict(hoff=4., hea=3., heb=-5., hec=2., hda=6., hdb=-4., hdc=0.)
    base = dict(check.HUB, off=0, n=6400, uq=0.)
    # rising edges forward at 30 (A), 270 (B), 150 (C), high for 180 degrees; hysteresis: half of it late, whatever the way
    for name, more, w in (("placement and duty errors", err, 40.), ("backward", err, -40.), ("hysteresis", dict(err, hhyst=8.), 40.),
                          ("hysteresis, backward", dict(err, hhyst=8.), -40.)):
        rows, edges = check.model(exe, dict(base, w0=w, **more))
        late, codes, worst, seen = more.get("hhyst", 0) / 2 * np.sign(w), [int(x) for x in edges[:, 1]], 0, set()
        for k in range(1, len(edges)):
            bit = codes[k] ^ codes[k - 1]
            x = {4: 0, 2: 1, 1: 2}[bit]
            up = bool(codes[k] & bit) == (w > 0)  # the edge that rises going forward
            place = (30, 270, 150)[x] + err["hoff"] + (err["hea"], err["heb"], err["hec"])[x] + (0 if up else 180 + (err["hda"], err["hdb"], err["hdc"])[x])
            at = np.degrees(np.interp(edges[k, 0], rows[:, 0], rows[:, check.TH]))
            worst = max(worst, apart(at, place + late, 360))
            seen.add((x, up))
        test(len(seen) == 6 and worst < 0.15, "hall sensors, %s: %d edges, at most %.2f electrical deg away" % (name, len(edges), worst))
    rows, edges = check.model(exe, dict(base, w0=80., n=32000, hjit=2., hdiv=24))
    at = np.degrees(np.interp(edges[:, 0], rows[:, 0], rows[:, check.TH]))
    dev = (at + 30) % 60 - 30 - 30 * np.sign((at + 30) % 60 - 30)  # places: 30, 90, 150...
    test(abs(dev.std() - 2) < 0.15 and abs(dev.mean()) < 0.2, "hall sensors, jitter of 2 deg: %.2f deg over %d edges, mean %.2f" % (dev.std(), len(edges), dev.mean()))


def main():
    with tempfile.TemporaryDirectory() as tmp:
        model = check.build(check.MODEL, os.path.join(tmp, "model_run"))
        lib = library.resolve("dev", os.path.join(ROOT, ".cache", "lib"))["path"]
        objs, _ = build.build_library(lib, os.path.join(tmp, "build"), os.cpu_count())
        exe = os.path.join(tmp, "pins")
        err = build.build_example(lib, os.path.join(check.HERE, "pins", "pins.ino"), objs, exe)
        if err:
            sys.exit(err)
        halls(model)
        magnets(exe, tmp)
        turning(exe, tmp)
        currents(exe, tmp)
    print("sensors: %s" % ("all passed" if all(results) else "%d FAILED" % results.count(False)))
    return 0 if all(results) else 1


if __name__ == "__main__":
    sys.exit(main())
