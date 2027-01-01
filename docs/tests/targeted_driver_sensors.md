# Angle sensors of the drivers library

**What is tested.** The sensor chips that the drivers library can read, each one imitated from its datasheet: start, angle, turns both ways, speed, settings of the chip, a reading that is lost or damaged. Two sensors built on another one: a filter of small vibrations, and hall sensors of any spacing.

**What must happen.** The position and the speed must be those of the magnet. A setting must arrive in the chip. A bad reading must not move the position.

[All the tests](README.md)
