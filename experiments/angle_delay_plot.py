#!/usr/bin/env python3
"""Chart of the results of angle_delay.py.   python3 experiments/angle_delay_plot.py <results.json> <out.png>"""
import json, sys
import matplotlib
matplotlib.use("Agg")
import matplotlib.pyplot as plt

res = json.load(open(sys.argv[1]))
INK, MUTED, GRID, BG = "#0b0b0b", "#52514e", "#e1e0d9", "#ffffff"
LINES = [  # run, colour, label, height of the label
    ("estimated_smooth_isr_adv", "#257de0", "Voltage + advance + motor model\n(current loop: same curve, with or without advance)", 107),
    ("current_hall_isr_raw", "#f47230", "Current loop, raw halls (60° steps)", 82),
    ("voltage_smooth_isr_adv", "#00b894", "Voltage + advance", 45),
    ("voltage_smooth_isr_raw", "#f2a600", "Voltage, as today", -72)]
plt.rcParams["font.family"] = "DejaVu Sans"
fig, ax = plt.subplots(figsize=(11, 6), facecolor=BG)
ax.set_facecolor(BG)
for name, col, label, y in LINES:
    r = [x for x in res[name] if 250 < x["rpm"] < 6470]
    n = 5
    x = [sum(q["rpm"] for q in r[i:i + n]) / n for i in range(0, len(r) - n, n)]
    v = [100 * sum(q["tpa"] for q in r[i:i + n]) / n for i in range(0, len(r) - n, n)]
    ax.plot(x, v, color=col, lw=2, solid_capstyle="round")
    ax.plot([6620, 6760], [y, y], color=col, lw=4, solid_capstyle="butt", clip_on=False)
    ax.text(6850, y, label, color=INK, fontsize=9.5, va="center")
ax.axhline(0, color=MUTED, lw=1)
ax.text(300, -8, "below 0: the motor brakes", color=MUTED, fontsize=9, va="center")
ax.set_xlim(0, 6500); ax.set_ylim(-90, 110); ax.set_yticks(range(-75, 101, 25))
ax.set_yticklabels(["%d%%" % t for t in range(-75, 101, 25)])
ax.set_xlabel("Motor speed (rpm)", color=MUTED); ax.tick_params(colors=MUTED, length=0)
ax.grid(axis="y", color=GRID, lw=0.8); ax.set_axisbelow(True)
for s in ax.spines.values(): s.set_visible(False)
fig.text(0.065, 0.945, "Without compensation, voltage mode stops pushing at about 4500 rpm", fontsize=14, color=INK, weight="bold")
fig.text(0.065, 0.9, "Torque per ampere, 100% = ideal. Simulated 5065 motor (KV 294, 7 pole pairs), 25.2 V, 20 A asked, smoothed halls,\n"
         "control loop in the PWM interrupt every 50 µs", fontsize=9.5, color=MUTED, va="center")
fig.subplots_adjust(left=0.065, right=0.62, top=0.85, bottom=0.1)
fig.savefig(sys.argv[2], dpi=170, facecolor=BG)
