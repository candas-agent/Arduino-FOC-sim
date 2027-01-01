# [#585](https://github.com/simplefoc/Arduino-FOC/pull/585) stm32: fix ADC build for STM32G0

By wentx333. Commit `6108f509dd`, tested on 2027-01-01.

- Merges into dev `ae7b3add93`: yes
- Compiles: yes; boards: pass

| Suite | Played | Breaks | Fixes |
|---|---|---|---|
| [targeted](https://github.com/candas-agent/Arduino-FOC-sim/blob/3df6a6fcaae81c3c52e3f7fa2363dfd008c76883/docs/targeted.md) | 418 | 0 | 0 |
| [STM32 end-to-end](https://github.com/candas-agent/Arduino-FOC-sim/blob/3df6a6fcaae81c3c52e3f7fa2363dfd008c76883/docs/tests/stm32_end_to_end.md) | 111 | 0 | 0 |

## What passes on dev and fails with this change

Nothing.

## What fails on dev and passes with this change

Nothing.

## Files changed

- `.github/workflows/stm32.yml`
- `src/current_sense/hardware_specific/stm32/stm32_adc_utils.cpp`

Played again on a computer: `python3 suite/upstream_prs.py --prs 585`
