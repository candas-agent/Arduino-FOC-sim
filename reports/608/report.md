# [#608](https://github.com/simplefoc/Arduino-FOC/pull/608) Start LowPassFilter from the first sample instead of from zero

By eps82-pitt. Commit `6d3342ae4f`, tested on 2026-12-30.

- Merges into dev `ae7b3add93`: yes
- Compiles: yes

| Suite | Played | Breaks | Fixes |
|---|---|---|---|
| [examples](https://github.com/candas-agent/Arduino-FOC-sim/blob/fad7abc35ca20ea73c84e4b0e5f53c6990d529c7/docs/tests/README.md) | 878 | 0 | 0 |
| [targeted](https://github.com/candas-agent/Arduino-FOC-sim/blob/fad7abc35ca20ea73c84e4b0e5f53c6990d529c7/docs/targeted.md) | 1177 | 0 | 1 |
| [end-to-end](https://github.com/candas-agent/Arduino-FOC-sim/blob/fad7abc35ca20ea73c84e4b0e5f53c6990d529c7/docs/phased.md) | 1837 | 0 | 0 |
| [low-side](https://github.com/candas-agent/Arduino-FOC-sim/blob/fad7abc35ca20ea73c84e4b0e5f53c6990d529c7/docs/tests/low_side.md) | 773 | 0 | 0 |

842 of the 847 simulations of the examples compared give the same numbers as dev.

## What passes on dev and fails with this change

Nothing.

## What fails on dev and passes with this change

| Suite | Tests | Fixed tests | Fixed test | Why |
|---|---|---|---|---|
| targeted | [Calculations](https://github.com/candas-agent/Arduino-FOC-sim/blob/fad7abc35ca20ea73c84e4b0e5f53c6990d529c7/docs/tests/targeted_math.md) | 1 | `math/filter` | a new low-pass filter starts from 0 instead of its first input (simplefoc/Arduino-FOC#433, fixed by simplefoc/Arduino-FOC PR 608). Hidden in a running motor: with a measured sampling time, a filter not called for 0.3 s starts again from its input, and the start of the motor takes longer; not with a fixed sampling time |

## Files changed

- `src/common/lowpass_filter.cpp`
- `src/common/lowpass_filter.h`

Played again on a computer: `python3 suite/upstream_prs.py --prs 608 --phased`
