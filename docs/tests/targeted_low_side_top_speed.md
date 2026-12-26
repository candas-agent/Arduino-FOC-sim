# Low-side current sense, top speed

**What is tested.** The motor receives a constant current from standstill to its top speed, then turns the other way. The voltage runs out near the top speed, and the time left to measure the current is the shortest there.

**What must happen.** When the settings of the library leave enough time to measure, the current must stay close to the target. Without enough time, the report only shows how high the current goes.

[All the tests](README.md)
