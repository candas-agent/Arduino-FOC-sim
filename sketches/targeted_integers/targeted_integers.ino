// The macros of foc_utils with integers (suite/targeted.py, docs/targeted.md). In a sketch of their own: a library
// whose version of them refuses an integer fails this case only, the others still run.
#include <SimpleFOC.h>
#include "sim_truth.h"

static void check(bool ok, const char* name, long value, long want) {
  char line[200];
  snprintf(line, sizeof line, "CHECK %s %s | %ld, %ld expected", ok ? "ok" : "FAIL", name, value, want);
  Serial.println(line);
}
void setup() {
  Serial.begin(115200);
  volatile int minus = -7, zero = 0, plus = 7;  // volatile: computed at run time
  volatile long far = 2000000000L;
#define CHECK(name, expr, want) { const long v = (long)(expr); check(v == (want), name, v, want); }
  CHECK("_sign, integers [negative]", _sign(minus), -1);
  CHECK("_sign, integers [0]", _sign(zero), 0);
  CHECK("_sign, integers [usual]", _sign(plus), 1);
  CHECK("_sign, integers [large]", _sign(far), 1);
  CHECK("_constrain, integers [negative]", _constrain(minus, -5, 5), -5);
  CHECK("_constrain, integers [0]", _constrain(zero, -5, 5), 0);
  CHECK("_constrain, integers [usual]", _constrain(plus, -5, 5), 5);
  CHECK("_round, integers [negative]", _round(minus), -7);
  CHECK("_round, integers [0]", _round(zero), 0);
  CHECK("_round, integers [usual]", _round(plus), 7);
  Serial.println("DONE");
  sim_end();
}
void loop() {}
