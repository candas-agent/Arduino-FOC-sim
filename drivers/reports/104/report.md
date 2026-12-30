# [#104](https://github.com/simplefoc/Arduino-FOC-drivers/pull/104) Update STM32HWEncoder and STM32G4Cordic to compile on STM32Core v3

By Moddingear. Commit `5e63f16c33`, tested on 2026-12-30.

- Merges into dev `1f67e02e68`: yes
- Compiles: yes; boards: 2 fail, but not only here: Test compile (STMicroelectronics:stm32:GenF1:pnum=BLUEPILL_F103C8, - name: STMicroelectronics:stm..., Test compile (STMicroelectronics:stm32:Nucleo_64:pnum=NUCLEO_F411RE, - name: STMicroelectronics:s...
- Played with the main library, dev `ae7b3add93`; only the tests that use what it changes

| Suite | Played | Breaks | Fixes |
|---|---|---|---|
| [targeted](https://github.com/candas-agent/Arduino-FOC-sim/blob/c82ecc9501fed555d6601ad25170b407ece277d2/docs/targeted.md) | 54 | 0 | 0 |

## What passes on dev and fails with this change

Nothing.

## What fails on dev and passes with this change

Nothing.

## Files changed

- `src/encoders/stm32hwencoder/STM32HWEncoder.cpp`
- `src/encoders/stm32hwencoder/STM32HWEncoder.h`
- `src/utilities/stm32math/STM32G4CORDICTrigFunctions.cpp`

Played again on a computer: `python3 suite/upstream_prs.py --repo simplefoc/Arduino-FOC-drivers --prs 104`
