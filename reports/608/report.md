# [#608](https://github.com/simplefoc/Arduino-FOC/pull/608) Start LowPassFilter from the first sample instead of from zero

By eps82-pitt. Commit `6d3342ae4f`, tested on 2026-12-24.

- Merges into dev `ae7b3add93`: yes
- Compiles: yes

| Suite | Played | Breaks | Fixes |
|---|---|---|---|
| [examples](https://github.com/candas-agent/Arduino-FOC-sim/blob/34f2207f1c3e221eef9c13700fed6205a85fa4ab/docs/tests/README.md) | 877 | 0 | 0 |
| [targeted](https://github.com/candas-agent/Arduino-FOC-sim/blob/34f2207f1c3e221eef9c13700fed6205a85fa4ab/docs/targeted.md) | 628 | 0 | 1 |
| [end-to-end](https://github.com/candas-agent/Arduino-FOC-sim/blob/34f2207f1c3e221eef9c13700fed6205a85fa4ab/docs/phased.md) | 1837 | 0 | 0 |

846 of the 846 simulations of the examples compared give the same numbers as dev.

## What passes on dev and fails with this change

Nothing.

## What fails on dev and passes with this change

| Suite | Tests | Fixed tests | Fixed test | Why |
|---|---|---|---|---|
| targeted | [Calculations](https://github.com/candas-agent/Arduino-FOC-sim/blob/34f2207f1c3e221eef9c13700fed6205a85fa4ab/docs/tests/targeted_math.md) | 1 | `math/filter` | a new low-pass filter starts from 0 instead of its first input (simplefoc/Arduino-FOC#433, fixed by simplefoc/Arduino-FOC PR 608). Hidden in a running motor: with a measured sampling time, a filter not called for 0.3 s starts again from its input, and the start of the motor takes longer; not with a fixed sampling time |

## Files changed

- `src/common/lowpass_filter.cpp`
- `src/common/lowpass_filter.h`

Played again on a computer: `python3 suite/upstream_prs.py --prs 608 --phased`
