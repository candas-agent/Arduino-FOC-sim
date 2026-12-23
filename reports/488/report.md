# [#488](https://github.com/simplefoc/Arduino-FOC/pull/488) Fix issue with angle wrap-around

By rengels. Commit `3a4728f0e7`, tested on 2026-12-23.

- Merges into dev `ae7b3add93`: yes
- Compiles: yes

| Suite | Played | Breaks | Fixes |
|---|---|---|---|
| [examples](https://github.com/candas-agent/Arduino-FOC-sim/blob/f2f247490afb9ca991a70f4778710e9c8afaa68f/docs/tests/README.md) | 877 | 0 | 0 |
| [targeted](https://github.com/candas-agent/Arduino-FOC-sim/blob/f2f247490afb9ca991a70f4778710e9c8afaa68f/docs/targeted.md) | 619 | 0 | 0 |
| [end-to-end](https://github.com/candas-agent/Arduino-FOC-sim/blob/f2f247490afb9ca991a70f4778710e9c8afaa68f/docs/phased.md) | 1837 | 0 | 0 |

875 of the 877 simulations of the examples give exactly the same numbers as dev.

## What passes on dev and fails with this change

Nothing.

## What fails on dev and passes with this change

Nothing.

## What fails on dev too, in another way

| Suite | Tests | Failed tests | Failing test | Why |
|---|---|---|---|---|
| targeted | [PWM sensor](https://github.com/candas-agent/Arduino-FOC-sim/blob/f2f247490afb9ca991a70f4778710e9c8afaa68f/docs/tests/targeted_read_pwm.md) | 1 | `read_pwm/interrupts1_mp_freq920` | PWM, constructor with the frequency: speed turning forward [920 Hz]: mean 4.6761 turn/s, largest 5.39, true 4.6000 (dev: PWM, constructor with the frequency: mean speed at rest [920 Hz]) |

## Files changed

- `src/common/base_classes/Sensor.cpp`
- `src/common/base_classes/Sensor.h`

Played again on a computer: `python3 suite/upstream_prs.py --prs 488 --phased`
