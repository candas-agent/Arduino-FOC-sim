# [#608](https://github.com/simplefoc/Arduino-FOC/pull/608) Start LowPassFilter from the first sample instead of from zero

By eps82-pitt. Commit `6d3342ae4f`, tested on 2026-12-24.

- Merges into dev `ae7b3add93`: yes
- Compiles: yes

| Suite | Played | Breaks | Fixes |
|---|---|---|---|
| [examples](https://github.com/candas-agent/Arduino-FOC-sim/blob/8b23dda1d524da1266d802de01467358a25fba33/docs/tests/README.md) | 877 | 0 | 0 |
| [targeted](https://github.com/candas-agent/Arduino-FOC-sim/blob/8b23dda1d524da1266d802de01467358a25fba33/docs/targeted.md) | 628 | 0 | 0 |
| [end-to-end](https://github.com/candas-agent/Arduino-FOC-sim/blob/8b23dda1d524da1266d802de01467358a25fba33/docs/phased.md) | 1837 | 0 | 0 |

846 of the 846 simulations of the examples compared give the same numbers as dev.

## What passes on dev and fails with this change

Nothing.

## What fails on dev and passes with this change

Nothing.

## Files changed

- `src/common/lowpass_filter.cpp`
- `src/common/lowpass_filter.h`

Played again on a computer: `python3 suite/upstream_prs.py --prs 608 --phased`
