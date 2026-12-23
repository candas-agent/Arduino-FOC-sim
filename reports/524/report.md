# [#524](https://github.com/simplefoc/Arduino-FOC/pull/524) Fix potential undefined behavior in sin/cos

By dekutree64. Commit `fd34b4a5f4`, tested on 2026-12-23.

- Merges into dev `ae7b3add93`: yes
- Compiles: yes; boards: pass

| Suite | Played | Breaks | Fixes |
|---|---|---|---|
| [examples](https://github.com/candas-agent/Arduino-FOC-sim/blob/9ad4573fb8c517f599c2799e98746ced5237da9b/docs/tests/README.md) | 877 | 0 | 0 |
| [targeted](https://github.com/candas-agent/Arduino-FOC-sim/blob/9ad4573fb8c517f599c2799e98746ced5237da9b/docs/targeted.md) | 619 | 0 | 0 |
| [end-to-end](https://github.com/candas-agent/Arduino-FOC-sim/blob/9ad4573fb8c517f599c2799e98746ced5237da9b/docs/phased.md) | 1837 | 0 | 204 |

877 of the 877 simulations of the examples give exactly the same numbers as dev.

## What passes on dev and fails with this change

Nothing.

## What fails on dev and passes with this change

| Suite | Tests | Fixed tests | Fixed test | Why |
|---|---|---|---|---|
| end-to-end | [openloop](https://github.com/candas-agent/Arduino-FOC-sim/blob/9ad4573fb8c517f599c2799e98746ced5237da9b/docs/tests/sensor_openloop.md) | 204 | `phased/drone-openloop-3pwm-estimated_current-cascade-sine-perfect-none` | failed on dev |

## Files changed

- `src/common/foc_utils.cpp`

Played again on a computer: `python3 suite/upstream_prs.py --prs 524 --phased`
