# [#612](https://github.com/simplefoc/Arduino-FOC/pull/612) Reject RP2040 PWM pins that share a slice/channel

By KY-google. Commit `fcf5632068`, tested on 2026-12-27.

- Merges into dev `ae7b3add93`: yes
- Compiles: not compiled in the simulator

Not played: the simulator does not compile the files it changes.


## Files changed

- `src/drivers/hardware_specific/rp2040/rp2040_mcu.cpp`
