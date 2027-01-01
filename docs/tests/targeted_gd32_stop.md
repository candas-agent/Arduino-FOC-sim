# Emergency stop input of a GD32F130

**What is tested.** The emergency stop pin of the timer, which the GD32 code of the library sets when it is built with `TIMER_BLDC_EMERGENCY_SHUTDOWN_PIN`, on a simulated GD32F130 ([more](../gd32.md)).

**What must happen.** A low level must stop the six outputs at once without the program, and they must start again only when the program asks.

[All the tests](README.md)
