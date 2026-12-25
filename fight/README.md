# Robot fight scenarios

What happens to the battery and the MOSFETs of a fighting robot: two hoverboard wheels with hall sensors, and a
spinning weapon driven by a 5065 outrunner. This branch only: these tests are not part of the simulation suite.

```
python3 fight/fight.py --list          # the scenarios
python3 fight/fight.py                 # all of them (about 15 min on 4 cores)
python3 fight/fight.py 'wheel/jam/*'   # some
```

One line per run in `out/fight/results.csv`; `trace.csv` and `power.csv` of each run are beside it
([docs/power.md](../docs/power.md)). The name is `what/control_limit/protection board`, for the weapon
`what/sensor/control_limit/energy/protection board`; `observer_ol`: started in open loop; `real`: hot copper (R + 40 %)
and an amplifier with an offset, a gain error and noise.

The end of a name says what changes: `fast` a loop of 200 us instead of 505, `worst` pessimistic MOSFETs and cooling,
`brake1` a brake resistor of 1 Ohm, `off1ms` / `driver_off` the firmware switches the driver off 1 / 2 ms after the battery is lost, `0.5mF` the bus capacitor, `37V` a half
empty battery, `ramp3s` the open loop start, `hot`, `offset`, `gain`, `noise` one error of `real` alone.

The wheel sketch runs one loop every 505 us, the rate measured on an STM32F103 (64 MHz, no FPU).

**Nothing here was measured on a robot.** [scenarios.py](scenarios.py) says where each value comes from. The results show
trends and which cases are dangerous, not exact numbers.

## What it shows

- The MOSFETs are destroyed when the battery is lost (connector, protection board) while the motor sends energy back: the
  bus goes from 42 V to their breakdown voltage in a few milliseconds. A larger capacitor does not help. Switching the
  driver off within 2 ms does (54 V at most with 30 A).
- Losing the battery while accelerating is harmless.
- Braking a weapon with a full battery opens the protection board on its voltage limit, which leads to the first case.
- 30 A per wheel opens a 30 A protection board during the first start. So does control by voltage.
- A blocked wheel is harmless for 30 s with a current limit of 15 A, and destroys the MOSFETs with control by voltage.
- A brake resistor keeps the bus low without the battery, or on a lab supply that takes nothing back. Weapon on a board
  of 45 V MOSFETs (`phoque`), 40 A: 1 Ohm holds 37 V, 2 Ohm is too much; about 900 W and 1.2 kJ per stop. Without it the
  driver must be off within 1 ms. Both wheels, 30 A: 1.5 Ohm holds 51 V; 700 W, 35 J.
- The bus guard of [bus_guard.h](sketches/bus_guard.h) (`guard_*`; on top of the library) switches the driver off above
  a voltage. Wheels, cut at 50 V, battery lost in the middle of the braking (`lost_braking`): 63 V at most with 15 A,
  67 V with 20 A; with 30 A it touches the breakdown at 80 V for some
  moments of the cut (75 V with the watchdog, 62 V with the watchdog and 2 mF). One look per loop of 505 us is enough, the analog watchdog (`wd`)
  gains a few volts. It does not cut in a normal start, reverse, stop, jam or landing.
- Noise on the measured voltage (`noise_*`): up to 60 counts (1 V) of noise make no false cut, spikes of 10 V in 1 % of the
  readings make 10 to 14 in 4 s. Reading again at once (`reread`) removes them without a delay. Waiting for a second loop
  (`two_loops`) also does, but the bus goes 4 to 6 V higher. Spikes locked to the PWM, hitting both readings, are not
  modelled.
- Time to read the voltage (`read_lost`, `read_drive`): `vbus_read_us` is a read that blocks the loop, as
  `_readRegularADCVoltage()` of the library does; 0 is a read in the background (DMA). On the loop of 505 us and with 15 A,
  the bus reaches 62 to 67 V for any read of 0 to 100 us, and the wheel is driven as well up to 20 us (50 us: up to 8 A more at the
  current peak of a reversal). Reading again costs 1 V at most. The total time of the loop matters more: 1 ms still holds 66 V,
  1.1 ms (1 ms + a read of 100 us) reaches the breakdown at 80 V. 30 A has no margin in any case.
- A whole fight in one run (`whole`, 26 s, eleven moments; `python3 fight/phases.py` prints one line per moment). Without protection
  one moment destroys the MOSFETs, with 15 and 30 A, torque or velocity: the battery contact lost for 20 ms while braking.
  With the guard nothing is destroyed: 55 to 60 V with 15 A, 72 to 80 V with 30 A. The same loss while pushing lets the bus fall to
  14 to 21 V, close to a reset of the board. `guard_restart` starts again from the speed of the wheel after a radio loss: 14 A
  instead of 48 at the worst. Control by voltage takes 160 A from the battery and opens the 60 A protection board when the wheel jams.
- A motor wire that comes off (`phase_*`, `!phase_open=a`): nothing breaks (49 V, MOSFETs at 38 C at most), but the wheel loses
  its torque in part and may stay stuck at standstill. The current controller winds up: 49 A with a limit of 15 A while
  braking, 59 A when the contact comes back. [phase_guard.h](sketches/phase_guard.h) finds the wire in 15 to 31 ms on a turning
  wheel and in about 100 ms on a wheel that is blocked or starts (peak of 44 to 49 A before), switches the wheel off and tries again every 0.5 s: no peak when the contact
  comes back while it is off. On a blocked wheel one position out of two hides the open wire (about half the torque is
  still there). No false detection in 70 runs with all wires on, half of them with offset, gain error and noise on the currents (`phase_ok_*`).
- The wheel sketch measures two phase currents, C = -A - B. Each wire off in turn (`two_*`), with the errors of an F103 board
  and with far worse ones (1 A, 10 %, 0.3 A of noise): found in all 96 runs on a wheel that turns or starts, whichever the wire,
  in 16 of 24 on a blocked wheel. No false detection in the 40 runs with all wires on (`two_ok_*`).
- RC battery of 6 cells without a protection board (`pack_*`; 22.2 V, 8 Ah) instead of 10 cells: 13 km/h full and 11 almost empty,
  instead of 22 and 18. Lost while braking, at 20 moments, it still destroys the MOSFETs without the guard (80 V, up to 12 J). With the
  guard at 32 V the bus stays below 47 / 50 / 57 V with 15 / 20 / 30 A: 30 A per wheel has a margin again. The weak point is a
  contact lost for 20 ms while pushing: the bus falls to 3 to 10 V, so the board resets (14 to 22 V with 10 cells). The two wheels
  take 70 A at most and give 28 A back.
- `driver_off` (54 V) was optimistic: the braking current had not built up yet when the driver was switched off.
- Switching back on a motor that still turns needs its current controller to start from the back-EMF, else 80 A flow and
  the bus rises again.
- Weapon on a 45 V board, cut at 38 V: 42 V with 1.4 mF, breakdown reached (about 1 J instead of 1 kJ) with 0.4 mF. The
  brake resistor is the real protection there. Fading the braking current out from 34.5 V (`both`) lets the weapon brake
  into a connected battery without a cut.
- A full battery makes the weapon faster than a calculation at 36 V: 2.7 kJ instead of 2.

## The model

- Robot of 13.6 kg on two driven wheels. The tyre transmits a limited torque and slips above it (`grip`), the robot
  itself is an inertia behind it. `grip=0`: the wheel is in the air. `wall=1`: the robot stops at once, the wheels can
  still slip. `load=500`: the wheel itself is blocked.
- Both wheels do the same thing: one is simulated, on half of the battery.
- Weapon in direct drive, alone on the battery. A hit takes half of the speed in 1 ms, or stops the weapon for 20 ms.
- Battery of 10 cells, full (42 V), 150 mOhm, with a protection board that opens at 30 A, at 60 A, or none.
- MOSFETs of a first generation hoverboard board (80 V), for the weapon too.

Not modelled: a motor whose driver is off and that something else turns so fast that its voltage exceeds the bus (it then
charges the bus through the diodes: above 22 km/h at 42 V for the wheel, 80 V at 43 km/h), the microcontroller losing its supply when the battery is cut, bus capacitors that fail before the MOSFETs,
the temperature of the motors, magnets losing strength.
