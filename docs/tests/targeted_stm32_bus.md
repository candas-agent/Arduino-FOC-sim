# Magnetic sensors on the SPI and I2C of an STM32

**What is tested.** Magnetic sensors send their angle over a few wires, SPI or I2C. A simulated STM32 processor reads three common ones with the real communication code of its Arduino core.

**What must happen.** The angle must be right over a whole turn, at the speed of communication asked by the user. When the sensor does not answer once, the angle must not jump.

[All the tests](README.md)
