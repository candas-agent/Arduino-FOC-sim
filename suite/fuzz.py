"""Random campaign: turns tests/fuzz.yaml into hand-written scenarios (same format as scenarios.yaml)."""
import random


def script(seed, sk, n_steps):
    """Steps of one seed: [{t, send | sim}], and a one-line text of the events."""
    r = random.Random(seed)
    p, vmax, tmax = sk["prefix"], float(sk["speed"]), float(sk["torque"])
    st = {"mc": 1, "en": 1, "tgt": 0.3 * vmax}
    steps = [{"t": 0.0, "send": "%sC1" % p}, {"t": 0.0, "send": "%s%.3g" % (p, st["tgt"])}]
    text = []
    t = 0.5
    kinds = ["target", "mt", "mc", "en", "vbus", "load", "pause"] + (["hall"] if sk.get("hall") else [])
    weights = [5, 1.5, 1.5, 1.5, 1, 1, 1] + ([1.5] if sk.get("hall") else [])
    for _ in range(n_steps):
        k = r.choices(kinds, weights)[0]
        ev = []  # (delay after t, "send"|"sim", text)
        if k == "target":
            if st["mc"] == 0:
                v = r.choice([-1, -0.5, 0, 0.5, 1]) * tmax
            elif st["mc"] == 2:
                v = r.choice([-20, -3, 0, 3, 20])
            else:
                v = r.choice([-1.2, -1, -0.5, -0.1, 0, 0.1, 0.5, 1, 1.2]) * vmax
            ev = [(0, "send", "%s%.4g" % (p, v))]
            st["tgt"] = v
        elif k == "mt":
            ev = [(0, "send", "%sT%d" % (p, r.choice(sk["torque_types"])))]
        elif k == "mc":
            m = r.choice([0, 1, 1, 2])
            ev = [(0, "send", "%sC%d" % (p, m))]
            if m == 0 and abs(st["tgt"]) > tmax:
                st["tgt"] = 0.5 * tmax
                ev.append((0, "send", "%s%.3g" % (p, st["tgt"])))
            st["mc"] = m
        elif k == "en":
            if st["en"]:
                d = r.choice([0.01, 0.1, 0.5])
                ev = [(0, "send", "%sE0" % p), (d, "send", "%sE1" % p)]
            else:
                ev = [(0, "send", "%sE1" % p)]
            st["en"] = 1
        elif k == "vbus":
            ev = [(0, "sim", "vbus=%.3g" % (float(sk["vbus"]) * r.choice([0.4, 0.6, 0.8, 1.0])))]
        elif k == "load":
            ev = [(0, "sim", "load=%.4g" % (float(sk["load"]) * r.choice([0, 0, 0.5, 1])))]
        elif k == "pause":
            ev = [(0, "sim", "loop_pause=%g" % r.choice([0.002, 0.005, 0.015]))]  # shorter than monitors: i_t
        elif k == "hall":
            f = r.choice(["drop", "swap", "open"])
            if f == "drop":
                ev = [(0, "sim", "hall_drop=%d" % r.choice([1, 1, 3]))]
            elif f == "swap":
                ev = [(0, "sim", "hall_swap=%s" % r.choice(["ab", "bc", "ca"])), (0.3, "sim", "hall_swap=none")]
            else:
                ev = [(0, "sim", "hall_open=%s" % r.choice("abc")), (0.3, "sim", "hall_open=none")]
        for d, kind, txt in ev:
            steps.append({"t": round(t + d, 6), kind: txt})
        text.append(", ".join(("!" if kind == "sim" else "") + txt for _, kind, txt in ev))
        t += max(d for d, _, _ in ev) + r.choice([0.3, 0.6, 1.0])
    return steps, "; ".join(text)


def scenarios(spec):
    """{id: scenario} for scenarios.yaml's format."""
    f = spec["fuzz"]
    out = {}
    first, count = int(f["seeds"]["first"]), int(f["seeds"]["count"])
    for name, sk in f["sketches"].items():
        for seed in range(first, first + count):
            steps, text = script(seed, sk, int(f["steps"]))
            out["fuzz/%s/%d" % (name, seed)] = {
                "example": name, "motor": sk["motor"], "series": f.get("series", "full"), "measure": False,
                "summary": "Random script, seed %d" % seed,
                "about": "Random script (seed %d): %s" % (seed, text),
                "override": dict({"monitors": sk.get("monitors", {})}, **(
                    # magnetic sensor reading at power-up, drawn apart so the command script stays the same
                    {"model": {"mag_offset": round(random.Random("mag%d" % seed).random(), 3)}}
                    if sk.get("magnetic") else {})),
                "src_needles": ["    %s:" % name],
                "steps": steps}
    return out
