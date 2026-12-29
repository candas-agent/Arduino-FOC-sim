# Monitoring and commands

**What is tested.** What the library writes on the serial port when a motor is monitored, and what it understands of the commands it receives.

**What must happen.** Each line must show the right values in the right order. Watching a motor must not change how it turns. A command must change the target and the limits it gives, and nothing else. A limit that makes no sense, such as a negative one, must be refused. A line that is too long must be ignored, and the next one read. A command that fails must say so.

[All the tests](README.md)
