# [#590](https://github.com/simplefoc/Arduino-FOC/pull/590) Reject RP2040 3-PWM pins sharing a compare channel

By misaacastillo, draft. Commit `c720e10ca7`, tested on 2026-12-24.

- Merges into dev `ae7b3add93`: yes
- Compiles: not compiled in the simulator

Not played: the simulator does not compile the files it changes.


## Files changed

- `src/drivers/hardware_specific/rp2040/rp2040_mcu.cpp`
