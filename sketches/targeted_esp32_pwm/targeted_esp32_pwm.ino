// Targeted test of the PWM code of the library for the ESP32 (suite/targeted.py, docs/targeted.md): src/drivers/hardware_specific/
// esp32 and the drivers of Espressif run as they are on the simulated registers of sim/esp32/mcu.cpp. The edges of the pins are
// followed one by one.
//   use: number of a line of USES: the motors that the program starts one after the other
// Every check runs:  CHECK <ok|FAIL> <name> [<board>] | <detail>
#include <SimpleFOC.h>
#include <stdarg.h>
#include "sim_truth.h"
#ifdef SIMPLEFOC_ESP32_USELEDC
#define BOARD SIM_BOARD_NAME ", LEDC"
#elif defined(SIMPLEFOC_ESP32_HW_DEADTIME)
#define BOARD SIM_BOARD_NAME ", dead time by the program"
#else
#define BOARD SIM_BOARD_NAME
#endif
#if defined(SIM_ESP32S3)
#define SIM_BOARD_NAME "ESP32-S3"
static const int PINS[12] = {4, 5, 6, 7, 15, 16, 17, 18, 8, 9, 10, 11};
#elif defined(SIM_ESP32C3)
#define SIM_BOARD_NAME "ESP32-C3"
static const int PINS[12] = {4, 5, 6, 7, 10, 3, 18, 19, 20, 21, 0, 1};
#elif defined(SIM_ESP32C6)
#define SIM_BOARD_NAME "ESP32-C6"
static const int PINS[12] = {18, 19, 20, 21, 22, 23, 2, 3, 4, 5, 6, 7};
#else
#define SIM_BOARD_NAME "ESP32"
static const int PINS[12] = {25, 26, 27, 32, 33, 14, 16, 17, 18, 19, 21, 22};
#endif

static void check(bool ok, const char* name, const char* fmt, ...) {
  char detail[400], line[600];
  va_list ap;
  va_start(ap, fmt);
  vsnprintf(detail, sizeof detail, fmt, ap);
  va_end(ap);
  snprintf(line, sizeof line, "CHECK %s %s [%s] | %s", ok ? "ok" : "FAIL", name, BOARD, detail);
  Serial.println(line);
}


// ---------------------------------------------------------------- the pins, followed for some periods
struct Seen {
  double high;         // part of the time
  double rise, fall;   // instants of the last edges [s]
  int rises;
  double first_rise;   // [s]
};
static Seen seen[12];
struct Pair { double both, off, gap[2]; };  // sides of a phase: both high, both low [part of the time]; shortest time from one off to the other on [s]
static Pair pair_[6];
static void follow(double seconds) {
  bool level[12];
  const double t0 = simMcuTime(), end = t0 + seconds;
  for (int k = 0; k < 12; k++) { level[k] = simPinHigh(PINS[k]); seen[k] = {0, -1, -1, 0, 0}; }
  for (auto& p : pair_) p = {0, 0, {1, 1}};
  for (double t = t0; t < end - 1e-12;) {
    const double next = fmin(simPinNext(), end);
    for (int k = 0; k < 12; k++) if (level[k]) seen[k].high += (next - t) / seconds;
    for (int k = 0; k < 6; k++) {
      if (level[2 * k] && level[2 * k + 1]) pair_[k].both += (next - t) / seconds;
      if (!level[2 * k] && !level[2 * k + 1]) pair_[k].off += (next - t) / seconds;
    }
    simAdvance(next - t);
    t = simMcuTime();
    for (int k = 0; k < 12; k++) {
      const bool now = simPinHigh(PINS[k]);
      if (now == level[k]) continue;
      level[k] = now;
      Seen& s = seen[k];
      if (!now) { s.fall = t; continue; }
      if (!s.rises++) s.first_rise = t;
      s.rise = t;
      if (seen[k ^ 1].fall >= 0) pair_[k / 2].gap[k & 1] = fmin(pair_[k / 2].gap[k & 1], t - seen[k ^ 1].fall);
    }
  }
}

// ---------------------------------------------------------------- the motors
struct Motor { int pwm; long f; };  // number of PWM outputs, frequency [Hz]
struct Use { const char* name; Motor m[4]; };
static const Use USES[] = {
    {"1PWM", {{1, 25000}}},
    {"2PWM", {{2, 25000}}},
    {"3PWM", {{3, 25000}}},
    {"4PWM", {{4, 25000}}},
    {"6PWM", {{6, 25000}}},
    {"two 3PWM", {{3, 25000}, {3, 25000}}},
    {"two 3PWM, 25 and 20 kHz", {{3, 25000}, {3, 20000}}},
    {"four 3PWM", {{3, 25000}, {3, 25000}, {3, 25000}, {3, 25000}}},
    {"three 4PWM", {{4, 25000}, {4, 25000}, {4, 25000}}},
    {"6PWM and two 3PWM", {{6, 25000}, {3, 25000}, {3, 25000}}},
    {"two 6PWM", {{6, 25000}, {6, 25000}}},
};
static const Use* use;
static void* params[4];
static int first[4];  // its first pin in PINS
static const float DEAD_ZONE = 0.02;
static PhaseState state[4][3];
static bool start(int m) {
  const int* p = PINS + first[m];
  const long f = use->m[m].f;
  for (auto& s : state[m]) s = PHASE_ON;
  switch (use->m[m].pwm) {
    case 1: params[m] = _configure1PWM(f, p[0]); break;
    case 2: params[m] = _configure2PWM(f, p[0], p[1]); break;
    case 3: params[m] = _configure3PWM(f, p[0], p[1], p[2]); break;
    case 4: params[m] = _configure4PWM(f, p[0], p[1], p[2], p[3]); break;
    default: params[m] = _configure6PWM(f, DEAD_ZONE, p[0], p[1], p[2], p[3], p[4], p[5]);
  }
  return params[m] != SIMPLEFOC_DRIVER_INIT_FAILED && params[m];
}
static void write(int m, const float* d) {
  switch (use->m[m].pwm) {
    case 1: _writeDutyCycle1PWM(d[0], params[m]); break;
    case 2: _writeDutyCycle2PWM(d[0], d[1], params[m]); break;
    case 3: _writeDutyCycle3PWM(d[0], d[1], d[2], params[m]); break;
    case 4: _writeDutyCycle4PWM(d[0], d[1], d[2], d[3], params[m]); break;
    default: _writeDutyCycle6PWM(d[0], d[1], d[2], state[m], params[m]);
  }
}
static const float SETS[5][4] = {{0.2, 0.5, 0.8, 0.35}, {0.05, 0.95, 0.5, 0.65}, {0.47, 0.53, 0.5, 0.11}, {0, 1, 0.5, 0.9}, {0.9, 0, 1, 0.4}};
// the motors 0 to n - 1 at once: the largest differences over the sets of duty cycles
static void outputs(int n, const char* when) {
  struct { double duty, freq, center, both, off_min, off_max, gap; int pin, at; } w[4];
  for (int m = 0; m < n; m++) w[m] = {0, 0, 0, 0, 1, 0, 1, 0, 0};
  for (int s = 0; s < 5; s++) {
    for (int m = 0; m < n; m++) write(m, SETS[(s + m) % 5]);
    simAdvance(3 / 20000.0);
    follow(200e-6 * 5);  // whole periods of 20 and 25 kHz
    for (int m = 0; m < n; m++) {
      const float* d = SETS[(s + m) % 5];
      const bool six = use->m[m].pwm == 6;
      const double T = 1.0 / use->m[m].f;
      double center = -1;
      for (int k = 0; k < (six ? 3 : use->m[m].pwm); k++) {
        if (use->m[m].pwm == 4 && k == 2) center = -1;  // 4PWM: two coils, each with its own bridge
        const int p = first[m] + (six ? 2 * k : k);
        const Seen& x = seen[p];
        const double got = six ? (x.high + 1 - seen[p + 1].high) / 2 : x.high;  // 6PWM: the two sides lose the same
        if (six && (d[k] == 0 || d[k] == 1)) continue;  // one side alone: its dead time is all on one side
        if (fabs(got - d[k]) > fabs(w[m].duty)) { w[m].duty = got - d[k]; w[m].pin = p; w[m].at = s; }
        if (d[k] == 0 || d[k] == 1) continue;
        const double f = x.rises > 1 ? (x.rises - 1) / (x.rise - x.first_rise) : 0;
        if (fabs(f - use->m[m].f) > fabs(w[m].freq)) w[m].freq = f - use->m[m].f;
        const double c = fmod(x.rise + (x.fall > x.rise ? x.fall : x.fall + T), 2 * T) / 2;  // middle of the pulse
        if (fabs(f - use->m[m].f) > 1e-3 * f) continue;
        if (center < 0) center = c;
        double e = fmod(c - center + 1.5 * T, T) - 0.5 * T;
        if (fabs(e) > fabs(w[m].center)) w[m].center = e;
      }
      if (six) for (int k = 0; k < 3; k++) {
        const Pair& q = pair_[first[m] / 2 + k];
        w[m].both = fmax(w[m].both, q.both);
        if (d[k] == 0 || d[k] == 1) continue;
        w[m].off_min = fmin(w[m].off_min, q.off);
        w[m].off_max = fmax(w[m].off_max, q.off);
        w[m].gap = fmin(w[m].gap, fmin(q.gap[0], q.gap[1]));
      }
    }
  }
  const double tol = 2 / 1024.0;  // two steps of the 10 bits of the LEDC driver, the coarser one
  for (int m = 0; m < n; m++) {
    const long f = use->m[m].f;
    check(fabs(w[m].freq) < 1e-3 * f, "frequency", "%s motor %d: %.0f Hz for %ld", when, m + 1, f + w[m].freq, f);
    check(fabs(w[m].duty) < tol, "duty cycle", "%s motor %d: largest error %.2f %% of the period, pin %d, asked for %.1f %%", when, m + 1, 100 * w[m].duty, PINS[w[m].pin],
          100 * SETS[(w[m].at + m) % 5][use->m[m].pwm == 6 ? (w[m].pin - first[m]) / 2 : w[m].pin - first[m]]);
    if (use->m[m].pwm > 1) check(fabs(w[m].center) * f < tol, "same middle", "%s motor %d: middles of the pulses of %s %.0f ns apart at most", when, m + 1,
                                 use->m[m].pwm == 4 ? "each coil" : "its phases", fabs(w[m].center) * 1e9);
    if (use->m[m].pwm != 6) continue;
    check(!w[m].both, "both sides", "%s motor %d: high and low side of a phase on together %.2f %% of the time", when, m + 1, 100 * w[m].both);
    // dead_zone: "a percentage of dead-time (both high and low side in low) for each pwm cycle". A cycle has two dead times:
    // between dead_zone / 2 each and dead_zone each, as on STM32 (sketches/targeted_stm32)
    check(w[m].off_min > DEAD_ZONE - 2 * tol && w[m].off_max < 2 * DEAD_ZONE + 2 * tol && w[m].gap * f > DEAD_ZONE / 2 - tol, "dead time",
          "%s motor %d: both sides off %.2f to %.2f %% of the time for a dead_zone of %.0f %%, shortest dead time %.0f ns", when, m + 1, 100 * w[m].off_min, 100 * w[m].off_max,
          100 * DEAD_ZONE, w[m].gap * 1e9);
  }
}
static void phaseStates(int m) {
  static const float D[3] = {0.3, 0.6, 0.45};
  static const PhaseState S[4] = {PHASE_OFF, PHASE_HI, PHASE_LO, PHASE_ON};
  static const char* NAMES[4] = {"off", "high side only", "low side only", "on again"};
  for (int n = 0; n < 4; n++) {
    state[m][1] = S[n];
    write(m, D);
    simAdvance(3 / 20000.0);
    follow(1e-3);
    const int p = first[m] + 2;
    const double hi = seen[p].high, lo = seen[p + 1].high;
    const bool want_hi = S[n] == PHASE_ON || S[n] == PHASE_HI, want_lo = S[n] == PHASE_ON || S[n] == PHASE_LO;
    const bool ok = fabs(hi - want_hi * D[1]) < 1.5 * DEAD_ZONE && fabs(lo - want_lo * (1 - D[1])) < 1.5 * DEAD_ZONE;
    const bool others = fabs(seen[p - 2].high - D[0]) < 1.5 * DEAD_ZONE && fabs(seen[p + 2].high - D[2]) < 1.5 * DEAD_ZONE;
    check(ok && others, "phase states", "phase B %s, duty 60 %%: high side on %.1f %%, low side %.1f %% of the time%s", NAMES[n], 100 * hi, 100 * lo, others ? "" : ", another phase changed");
  }
}

void setup() {
  SimpleFOCDebug::enable(&Serial);
  use = &USES[(int)sim_cfg("use", 0)];
  int n = 0, pins = 0;
  for (; n < 4 && use->m[n].pwm; n++) {
    first[n] = pins;
    pins += use->m[n].pwm;
    const bool ok = start(n);
#ifdef SIM_ESP32C6
    if (n && use->m[n].f != use->m[0].f) {  // three pairs of outputs, each with one frequency: two motors of 3 share a pair
      check(!ok, "refused", "no room for another frequency on this chip: motor %d %s", n + 1, ok ? "says it is right" : "refused");
      return;
    }
#endif
    check(ok, "starts", "motor %d of %s, %d PWM outputs in all: %s", n + 1, use->name, pins, ok ? "right" : "refused");
    if (!ok) return;
    if (n) outputs(n + 1, "after the start of the last one,");
  }
  if (n == 1) outputs(1, "alone,");
  if (use->m[0].pwm == 6) phaseStates(0);
}
void loop() {
  Serial.println("DONE");
  sim_end();
}
