# Battery, brake resistor and MOSFET temperatures

By default the supply is ideal: always `vbus`, whatever the current, and it takes back any braking energy. The MOSFETs
never heat up. Two optional parts of the model ([sim/model/power.h](../sim/model/power.h)) show what a hard test does to
the power stage: is the battery cut, how high does the bus go, how hot do the MOSFETs get. Both are **off by default**,
so the results of the suites do not depend on them, except in the few scenarios that ask for them. Three phase motors only.

**No value on this page was measured.** They come from data sheets or are estimates. Run a range, and read trends and
margins, not exact temperatures.

## Battery

Switched on by a bus capacitor, `cbus`. Values go under `model:` ([faults.md](faults.md)).

| Value | Meaning | Default |
|---|---|---|
| `cbus` | bus capacitor [F] | 0: ideal supply |
| `esr` | series resistance of that capacitor [Ohm]: the bus voltage then jumps at each PWM edge, by `esr` x the current of the motor | 0 |
| `rsup` | resistance of the battery, its wires and its protection board [Ohm] | 0.1 |
| `isink` | current the supply takes back [A]: 0 for a lab supply, 1000 for a battery | 0 |
| `isrc` | current limit of a lab supply [A] | 0: none |
| `vbr` | breakdown voltage of the MOSFETs [V]: they clamp the bus there, and take that energy | 0: none |
| `rbrake` | brake resistor across the bus [Ohm], beside a battery or a lab supply | 0: none |
| `vbrake` / `vbrake_hyst` | its switch closes above this voltage [V], opens this much below | 0 / 1 |
| `bms_idis` / `bms_tdis` | protection board, discharge over-current [A] and how long it must last [s] | 0: none / 0.1 |
| `bms_idis2` / `bms_tdis2` | second level, higher and faster | 0: none / 0.01 |
| `bms_ichg` / `bms_tchg` | charge over-current (braking) | 0: none / 0.5 |
| `bms_vmax` / `bms_tvmax` | voltage too high | 0: none / 1 |
| `bms_vmin` / `bms_tvmin` | voltage too low | 0: none / 1 |

The delays start when the current or the voltage passes its limit and start again after any break; the current is not filtered
beforehand (a filter of 1 ms, there up to release 0.5.0, made every cut 1 ms late). A real board may have a filter
of its own. The PWM ripple left by the bus capacitor (and its `esr`) counts: a mean current just above a limit is cut later, or not at all, if the
ripple brings it back under the limit at each period.

After a discharge fault the battery gives nothing any more but still takes braking current, after a charge fault the
opposite (the body diodes of the two MOSFETs of the board). It stays so until the end of the run. The fault
`battery_open=1` closes both ways: the plug came off.

Not modelled: state of charge (the open-circuit voltage stays `vbus`), the microcontroller that stops when the bus is
empty, a fuse, a protection board that closes again by itself, the voltage peak on its MOSFETs when it cuts.

Two boards sold for 10 cells in series, from their data sheets:

| | discharge | second level | charge | voltage too high | too low |
|---|---|---|---|---|---|
| [HCX-D124](https://www.litechpower.com/htmledit/uploadfiles//20180424205022069.pdf) | 30 A (20 to 40), 5 to 20 ms | | | 42.5 V, 0.5 to 2 s | 25 V, 50 to 200 ms |
| [10S4P scooter pack](https://digitalcontent.target.com/vault/1772841600/CLOUD_47341d7d-af30-4836-9319-152cc3271a19.pdf) (150 mOhm) | 60 A (50 to 70), 50 to 150 ms | 120 A, 2 to 18 ms | 24 A (19 to 29), 250 to 750 ms | 42.5 V, 0.5 to 1.5 s | 27 V, 0.5 to 1.5 s |

## MOSFET temperatures

`heat: 1` adds up the losses of each of the six MOSFETs: conduction, body diode, switching under the full bus voltage.
Heat flows from the junction to the case, to a heatsink shared by the six, to the air.

| Value | Meaning | Default | From |
|---|---|---|---|
| `rds`, `vf` | on resistance [Ohm], diode drop [V] (also used by the motor model) | 0.005, 0.8 | |
| `rds_tc` | rise of the resistance with temperature [1/K] | 0.006 | estimate |
| `sw_on` / `sw_off` | time voltage and current overlap at each edge [s] | 320e-9 / 100e-9 | circuit simulation of a Gen 1 hoverboard mainboard |
| `qrr` | reverse recovery charge of the diode [C] | 34e-9 | STP110N8F6 |
| `rth_jc` / `cth_j` | junction to case [K/W], die [J/K] | 0.75 / 0.015 | STP110N8F6 / estimate |
| `rth_cs` / `cth_c` | case to heatsink through an insulating pad, case | 1 / 0.8 | estimate |
| `rth_sa` / `cth_s` | heatsink to air, heatsink | 3 / 50 | estimate |
| `tamb` | air, and everything at power-up [deg C] | 25 | |

`sw_on` and `sw_off` come from a circuit simulation (ngspice, transistor models) of one leg of that mainboard with its gate
drive: it loses 0.7 to 1.2 times the values given here from 5 to 30 A. They were 400 and 150 ns, a guess, up to release 0.5.0: 1.3 to 2
times too much. The slower the gate, the more loss: other boards need their own values. The motor model does not take these
losses from the bus.

[STP110N8F6](https://static.chipdip.ru/lib/116/DOC019116798.pdf): 80 V, 6.5 mOhm at most, junction 175 deg C at most,
180 mJ in one breakdown.

## Results

`power.csv` in the folder of the run, every `rec_dt`: bus voltage, mean battery current (+ = discharge), protections that
tripped (sum of 1 discharge, 2 its second level, 4 charge, 8 voltage too high, 16 too low), energy taken by breakdown
[J], temperature of each junction (leg A high side, A low side, B...) and of the heatsink, energy the brake resistor turned
into heat [J].

Monitors in `events.csv`, which make a scenario fail: `battery_cut`, `bus_overvoltage` (the bus reached `vbr`), `mosfet_hot`
(above `mon_tj_max`, 175 deg C), `bus_voltage_high` (above `vbus_max`, set under `monitors:` of the scenario; the bus is not
clamped there, so the event gives the highest voltage).

With `cbus`, the examples suite also measures the highest bus voltage of each step (`bus_max`), compares it with the reference and
draws the bus voltage. `edge_hub_hall/braking_*` ([tests/edge_cases.yaml](../tests/edge_cases.yaml)) brake the same wheel with a lab
supply, a battery and a brake resistor.
