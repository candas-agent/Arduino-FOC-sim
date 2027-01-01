# Gate driver chips of the drivers library

**What is tested.** The chips that drive the transistors and are set through a serial bus, each one imitated from its datasheet: start, enable pin, every setting, every fault flag.

**What must happen.** After `enable()` the chip must drive the motor in the right mode, and after `disable()` it must not. Each setting must change its own bits only.

[All the tests](README.md)
