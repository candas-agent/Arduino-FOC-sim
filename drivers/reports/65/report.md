# [#65](https://github.com/simplefoc/Arduino-FOC-drivers/pull/65) DO NOT MERGE WIP. Add support for external SPI ADC on rp2040 and rp2350

By thomasfla, draft. Commit `488eff6b2a`, tested on 2026-12-30.

- Merges into dev `1f67e02e68`: yes
- Compiles: not compiled in the simulator
- Played with the main library, dev `ae7b3add93`; only the tests that use what it changes

Not played: the simulator does not compile the files it changes.


## Files changed

- `src/current/rp2350/README.md`
- `src/current/rp2350/RP2350PIOCurrentSense.cpp`
- `src/current/rp2350/RP2350PIOCurrentSense.h`
- `src/current/rp2350/bu79100g_parallel3.pio`
- `src/current/rp2350/bu79100g_parallel3.pio.h`
