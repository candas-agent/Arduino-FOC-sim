// Targeted test of the library's own STM32 code for a 6PWM driver (suite/targeted.py, docs/targeted.md):
// src/drivers/hardware_specific/stm32, compiled as it is, on the simulated timer registers of sim/stm32/stm32_def.h.
//   timer_choice   which timers it takes for the six pins: hardware 6PWM (three complementary pairs), software 6PWM (six
//                  independent outputs, dead time made by the code), or refused
//   timer_outputs  what the six pins then do: duty, dead time, never both sides on, one phase off
// Every check of the group runs:  CHECK <ok|FAIL> <name> | <detail>
#include <SimpleFOC.h>
#include <setjmp.h>
#include <signal.h>
#include <stdarg.h>
#include "sim_truth.h"
#include "stm32_def.h"

// other names for the hardware functions: those of the simulator (sim/hal.cpp) are linked too
#define _configure1PWM stm32_configure1PWM
#define _configure2PWM stm32_configure2PWM
#define _configure3PWM stm32_configure3PWM
#define _configure4PWM stm32_configure4PWM
#define _configure6PWM stm32_configure6PWM
#define _writeDutyCycle1PWM stm32_writeDutyCycle1PWM
#define _writeDutyCycle2PWM stm32_writeDutyCycle2PWM
#define _writeDutyCycle3PWM stm32_writeDutyCycle3PWM
#define _writeDutyCycle4PWM stm32_writeDutyCycle4PWM
#define _writeDutyCycle6PWM stm32_writeDutyCycle6PWM
#if __has_include("drivers/hardware_specific/stm32/stm32_searchtimers.cpp")
#define HAVE_STM32
#ifndef ARDUINO_ARCH_STM32
#define ARDUINO_ARCH_STM32  // as the STM32 core: some versions of the library look at this name
#endif
#include "drivers/hardware_specific/stm32/stm32_timerutils.cpp"
#include "drivers/hardware_specific/stm32/stm32_searchtimers.cpp"
#include "drivers/hardware_specific/stm32/stm32_mcu.cpp"
#endif

static void check(bool ok, const char* name, const char* fmt, ...) {
  char detail[400], line[600];
  va_list ap;
  va_start(ap, fmt);
  vsnprintf(detail, sizeof detail, fmt, ap);
  va_end(ap);
  snprintf(line, sizeof line, "CHECK %s %s | %s", ok ? "ok" : "FAIL", name, detail);
  Serial.println(line);
}

#ifdef HAVE_STM32
#define PA(n) (n)
#define PB(n) (16 + (n))
#define PC(n) (32 + (n))
#define F(ch, inv) (((ch) << 15) | ((inv) << 20))
// timer outputs of the pins used here, in the order of the STM32 Arduino core 2.7.1
static const PinMap f103rc[] = {  // variants/STM32F1xx/F103R(C-D-E)T/PeripheralPins.c
    {PA(6), TIM3, F(1, 0)},
    {PA(7), TIM1, F(1, 1)}, {PA(7) | ALT1, TIM3, F(2, 0)}, {PA(7) | ALT2, TIM8, F(1, 1)},
    {PA(8), TIM1, F(1, 0)}, {PA(8) | ALT1, TIM1, F(1, 0)}, {PA(9), TIM1, F(2, 0)}, {PA(9) | ALT1, TIM1, F(2, 0)},
    {PA(10), TIM1, F(3, 0)}, {PA(10) | ALT1, TIM1, F(3, 0)}, {PA(11), TIM1, F(4, 0)}, {PA(11) | ALT1, TIM1, F(4, 0)},
    {PB(0), TIM1, F(2, 1)}, {PB(0) | ALT1, TIM3, F(3, 0)}, {PB(0) | ALT2, TIM3, F(3, 0)}, {PB(0) | ALT3, TIM8, F(2, 1)},
    {PB(1), TIM1, F(3, 1)}, {PB(1) | ALT1, TIM3, F(4, 0)}, {PB(1) | ALT2, TIM3, F(4, 0)}, {PB(1) | ALT3, TIM8, F(3, 1)},
    {PB(6), TIM4, F(1, 0)}, {PB(7), TIM4, F(2, 0)}, {PB(8), TIM4, F(3, 0)}, {PB(9), TIM4, F(4, 0)},
    {PB(13), TIM1, F(1, 1)}, {PB(14), TIM1, F(2, 1)}, {PB(15), TIM1, F(3, 1)},
    {PC(6), TIM3, F(1, 0)}, {PC(6) | ALT1, TIM8, F(1, 0)}, {PC(7), TIM3, F(2, 0)}, {PC(7) | ALT1, TIM8, F(2, 0)},
    {PC(8), TIM3, F(3, 0)}, {PC(8) | ALT1, TIM8, F(3, 0)}, {PC(9), TIM3, F(4, 0)}, {PC(9) | ALT1, TIM8, F(4, 0)},
    {NC, nullptr, 0}};
static const PinMap b_g431b_esc1[] = {  // PeripheralPins_B_G431B_ESC1.c
    {PA(8), TIM1, F(1, 0)}, {PA(9), TIM1, F(2, 0)}, {PA(10), TIM1, F(3, 0)}, {PA(12), TIM1, F(2, 1)},
    {PB(15), TIM1, F(3, 1)}, {PC(13), TIM1, F(1, 1)}, {NC, nullptr, 0}};

enum Kind { REFUSED = -1, SOFTWARE = 0, HARDWARE = 1 };
static const char* kindName(int k) { return k == HARDWARE ? "hardware 6PWM" : k == SOFTWARE ? "software 6PWM" : "refused"; }
struct Pins { const char* name; const PinMap* map; int p[6]; Kind want; };  // p: A high, A low, B high, B low, C high, C low
static const Pins SETS[] = {
    {"F103, TIM1 pairs", f103rc, {PA(10), PB(15), PA(9), PB(14), PA(8), PB(13)}, HARDWARE},
    {"F103, TIM8 pairs", f103rc, {PC(6), PA(7), PC(7), PB(0), PC(8), PB(1)}, HARDWARE},
    {"B-G431B-ESC1", b_g431b_esc1, {PA(8), PC(13), PA(9), PA(12), PA(10), PB(15)}, HARDWARE},
    {"F103, pairs on TIM1 and TIM8", f103rc, {PA(8), PB(13), PC(7), PB(0), PA(10), PB(15)}, HARDWARE},
    {"F103, no complementary pins, three timers", f103rc, {PA(8), PA(9), PC(6), PC(7), PB(8), PB(9)}, SOFTWARE},
    {"F103, no complementary pins, two timers", f103rc, {PA(8), PA(9), PB(6), PB(7), PB(8), PB(9)}, SOFTWARE},
    {"F103, high and low sides swapped", f103rc, {PB(13), PA(8), PB(14), PA(9), PB(15), PA(10)}, REFUSED},
    {"F103, high and low sides of one phase swapped", f103rc, {PA(8), PB(13), PB(14), PA(9), PA(10), PB(15)}, REFUSED},
    {"F103, low side pins of two phases exchanged", f103rc, {PA(8), PB(14), PA(9), PB(13), PA(10), PB(15)}, REFUSED},
    {"F103, one low side on another timer", f103rc, {PA(8), PB(13), PA(9), PB(14), PA(10), PB(8)}, REFUSED},
    {"F103, one complementary pin, the rest not", f103rc, {PA(8), PA(9), PB(6), PB(7), PA(10), PB(15)}, REFUSED},
    {"F103, a pin without a timer", f103rc, {PA(8), PB(13), PA(9), PB(14), PA(10), PC(1)}, REFUSED},
};
static void resetBoard(const PinMap* map) {
  simTimersReset();
  numTimersUsed = numMotorsUsed = numTimersReserved = 0;
  sim_pin_map = map;
}
// an invalid memory access in the library's init is a failed check of that set of pins, not the end of the test
static bool crashed;
static sigjmp_buf crash_point;
static void onCrash(int) { siglongjmp(crash_point, 1); }
static STM32DriverParams* configure(const int* p, long f, float dz) {
  crashed = false;
  signal(SIGSEGV, onCrash);
  void* volatile x = SIMPLEFOC_DRIVER_INIT_FAILED;
  if (sigsetjmp(crash_point, 1) == 0) x = stm32_configure6PWM(f, dz, p[0], p[1], p[2], p[3], p[4], p[5]);
  else { crashed = true; x = SIMPLEFOC_DRIVER_INIT_FAILED; }
  signal(SIGSEGV, SIG_DFL);
  return x == SIMPLEFOC_DRIVER_INIT_FAILED ? nullptr : (STM32DriverParams*)x;
}
static const char* notAccepted() { return crashed ? "crash in the driver init (invalid memory access)" : "refused"; }
static const char* outputName(int pin, char* buf, size_t n) {
  auto it = sim_pin_af.find(pin);
  if (it == sim_pin_af.end()) snprintf(buf, n, "-");
  else snprintf(buf, n, "TIM%d_CH%d%s", simTimNumber((TIM_TypeDef*)it->second->peripheral),
                STM_PIN_CHANNEL(it->second->function), STM_PIN_INVERTED(it->second->function) ? "N" : "");
  return buf;
}
// from the timer outputs really connected to the pins, not from what the library says it did
static int realKind(const int* p) {
  int pairs = 0, single = 0;
  for (int k = 0; k < 3; k++) {
    auto h = sim_pin_af.find(p[2 * k]), l = sim_pin_af.find(p[2 * k + 1]);
    if (h == sim_pin_af.end() || l == sim_pin_af.end()) return REFUSED;
    const PinMap *a = h->second, *b = l->second;
    const bool same = a->peripheral == b->peripheral, chan = STM_PIN_CHANNEL(a->function) == STM_PIN_CHANNEL(b->function);
    if (same && chan && !STM_PIN_INVERTED(a->function) && STM_PIN_INVERTED(b->function)) pairs++;
    else if (same && !chan && !STM_PIN_INVERTED(a->function) && !STM_PIN_INVERTED(b->function)) single++;
  }
  return pairs == 3 ? HARDWARE : single == 3 ? SOFTWARE : REFUSED;
}

// RM0008 tables 82 and 86: which timer is behind each internal trigger ITR0..3 of a slave timer
static int triggerSource(int slave, int itr) {
  static const std::map<int, std::vector<int>> t = {{1, {5, 2, 3, 4}}, {2, {1, 8, 3, 4}}, {3, {1, 2, 5, 4}}, {4, {1, 2, 3, 8}},
                                                    {5, {2, 3, 4, 8}}, {8, {1, 2, 4, 5}}};
  auto it = t.find(slave);
  return it == t.end() ? 0 : it->second[itr];
}
static void timersRun(const char* set, long f) {
  std::map<int, TIM_TypeDef*> used;
  for (auto& x : sim_pin_af) { TIM_TypeDef* t = (TIM_TypeDef*)x.second->peripheral; used[simTimNumber(t)] = t; }
  bool ok = true;
  char text[300] = "", name[120];
  int masters = 0;
  for (auto& x : used) {
    TIM_TypeDef* t = x.second;
    const double freq = SIM_TIM_CLOCK / (t->PSC + 1.0) / (t->ARR + 1.0) / 2;
    const bool gated = (t->SMCR & TIM_SMCR_SMS) == LL_TIM_SLAVEMODE_GATED;
    const int from = gated ? triggerSource(x.first, (t->SMCR & TIM_SMCR_TS) >> 4) : 0;
    // running, centre-aligned, at the frequency asked; a slave waits for a timer that is used, runs and says so
    ok &= (t->CR1 & TIM_CR1_CEN) && (t->CR1 & TIM_CR1_CMS) && !(t->CR1 & TIM_CR1_UDIS) && fabs(freq / f - 1) < 0.002;
    if (gated) ok &= used.count(from) && (used[from]->CR2 & TIM_CR2_MMS) == LL_TIM_TRGO_ENABLE;
    else masters++;
    snprintf(text + strlen(text), sizeof text - strlen(text), "TIM%d %s %.0f Hz%s%s%s; ", x.first,
             t->CR1 & TIM_CR1_CEN ? "runs" : "STOPPED", freq, gated ? ", started by TIM" : "", gated ? String(from).c_str() : "",
             t->CR1 & TIM_CR1_UDIS ? ", updates blocked" : "");
  }
  snprintf(name, sizeof name, "%s: timers running together", set);
  check(ok && masters == 1, name, "%s", text);
}

static void timerChoice() {
  for (const Pins& s : SETS) {
    resetBoard(s.map);
    const bool accepted = configure(s.p, 20000, 0.02f) != nullptr;
    const int real = accepted ? realKind(s.p) : REFUSED;
    char o[6][16], text[200];
    for (int k = 0; k < 6; k++) outputName(s.p[k], o[k], sizeof o[k]);
    snprintf(text, sizeof text, "%s/%s %s/%s %s/%s", o[0], o[1], o[2], o[3], o[4], o[5]);
    check(!crashed && accepted == (s.want != REFUSED) && real == s.want, s.name, "expected: %s; got: %s%s%s", kindName(s.want),
          accepted ? real == REFUSED ? "accepted with wrong outputs" : kindName(real) : notAccepted(), accepted ? ", " : "", accepted ? text : "");
    if (accepted && s.want != REFUSED) timersRun(s.name, 20000);
  }
  // a second motor: other timers accepted, the same outputs refused
  resetBoard(f103rc);
  const bool one = configure(SETS[0].p, 20000, 0.02f) != nullptr;
  const bool again = configure(SETS[0].p, 20000, 0.02f) != nullptr;
  const bool two = configure(SETS[1].p, 20000, 0.02f) != nullptr;
  check(one && !again, "outputs already used by another motor", "first %s, same pins again %s", one ? "accepted" : "refused", again ? "accepted" : "refused");
  check(two && realKind(SETS[1].p) == HARDWARE, "second motor on another timer", "%s", two ? kindName(realKind(SETS[1].p)) : "refused");
}

struct Side { double high = 0, low = 0, gap = 0; long both = 0; };  // shares of the period, shortest gap [s], steps with both on
static Side leg(const int* p, int k) {
  const std::vector<char> h = pinSignal(p[2 * k]), l = pinSignal(p[2 * k + 1]);
  Side r;
  const long n = std::max(h.size(), l.size());
  if (!n) return r;
  auto on = [n](const std::vector<char>& v, long i) { return !v.empty() && v[(i % n + n) % n]; };
  long gap = n, last = -1, since = 0;  // last: 1 high side was on, 0 low side
  for (long i = 0; i < 2 * n; i++) {
    const bool a = on(h, i), b = on(l, i);
    if (i < n) { r.high += a; r.low += b; r.both += a && b; }
    if (!a && !b) { since++; continue; }
    const int now = a ? 1 : 0;
    if (last >= 0 && now != last) gap = std::min(gap, since);
    last = now;
    since = 0;
  }
  r.high /= n; r.low /= n;
  TIM_TypeDef* t = (TIM_TypeDef*)sim_pin_af[p[2 * k]]->peripheral;
  r.gap = r.high > 0 && r.low > 0 ? gap * (t->PSC + 1) / SIM_TIM_CLOCK : 0;
  return r;
}
static bool updatesOn(const int* p) {
  for (int k = 0; k < 6; k++) if (((TIM_TypeDef*)sim_pin_af[p[k]]->peripheral)->CR1 & TIM_CR1_UDIS) return false;
  return true;
}
static void text3(char* b, size_t n, const Side* s) {
  snprintf(b, n, "high/low sides on: A %.3f/%.3f, B %.3f/%.3f, C %.3f/%.3f of the period", s[0].high, s[0].low, s[1].high, s[1].low, s[2].high, s[2].low);
}

static void timerOutputs() {
  const long f = 20000;
  const float dz = 0.04f;
  const double period = 1.0 / f;
  for (int n : {0, 1, 3, 4, 5}) {
    const Pins& s = SETS[n];
    const char* kind = s.want == HARDWARE ? "hardware" : "software";
    char name[140], text[200];
    resetBoard(s.map);
    STM32DriverParams* params = configure(s.p, f, dz);
    if (!params || realKind(s.p) != s.want) {
      snprintf(name, sizeof name, "%s, %s: init", kind, s.name);
      check(false, name, "%s", params ? "wrong timer outputs" : notAccepted());
      continue;
    }
    Side x[3];
    auto read = [&]() { for (int k = 0; k < 3; k++) x[k] = leg(s.p, k); text3(text, sizeof text, x); };
    auto named = [&](const char* what) { snprintf(name, sizeof name, "%s, %s: %s", kind, s.name, what); return name; };
    PhaseState on[3] = {PhaseState::PHASE_ON, PhaseState::PHASE_ON, PhaseState::PHASE_ON};
    read();
    bool ok = true;
    for (int k = 0; k < 3; k++) ok &= x[k].high == 0 && x[k].low == 0;
    check(ok, named("all off after init"), "%s", text);
    // duties: the two sides share the period around the duty, and lose the same on each side for the dead time
    const double d[][3] = {{0, 0, 0}, {0.1, 0.5, 0.9}, {0.7, 0.3, 0.45}, {1, 0.02, 0.98}, {0.5, 0.5, 0.5}};
    bool duty_ok = true, both_ok = true, gap_ok = true, upd = true;
    double worst = 0, gmin = 1, gmax = 0;
    for (auto& u : d) {
      stm32_writeDutyCycle6PWM(u[0], u[1], u[2], on, params);
      read();
      upd &= updatesOn(s.p);
      for (int k = 0; k < 3; k++) {
        both_ok &= x[k].both == 0;
        const bool inside = u[k] > dz && u[k] < 1 - dz;
        const double e = inside ? (x[k].high + 1 - x[k].low) / 2 - u[k] : std::max(fabs(x[k].high - u[k]), fabs(1 - x[k].low - u[k])) > dz + 0.002 ? 1 : 0;
        if (fabs(e) > fabs(worst)) worst = e;
        duty_ok &= fabs(e) < 0.002 && x[k].high <= u[k] + 0.002 && x[k].low <= 1 - u[k] + 0.002;
        if (inside) { gmin = std::min(gmin, x[k].gap); gmax = std::max(gmax, x[k].gap); }
      }
    }
    check(duty_ok, named("duty"), "worst error of the mean voltage %.4f of the supply", worst);
    check(both_ok, named("never both sides on"), "%s", both_ok ? "over the whole period, at every duty" : "high and low side on together");
    // dead_zone: "a percentage of dead-time (both high and low side in low) for each pwm cycle". A cycle has two dead
    // times: between dead_zone / 2 each and dead_zone each
    gap_ok = gmin >= dz / 2 * period * 0.97 && gmax <= dz * period * 1.03;
    check(gap_ok, named("dead time"), "%.0f to %.0f ns for a dead_zone of %.2f at %ld Hz (%.0f ns of the period)", gmin * 1e9, gmax * 1e9, dz, f, dz * period * 1e9);
    check(upd, named("new duties applied"), "%s", upd ? "timer updates allowed after each write" : "timer updates still blocked after a write");
    const struct { PhaseState st; const char* what; bool high, low; } kinds[] = {
        {PhaseState::PHASE_OFF, "one phase off", false, false}, {PhaseState::PHASE_HI, "high side only", true, false},
        {PhaseState::PHASE_LO, "low side only", false, true}};
    for (auto& st : kinds) {
      bool good = true;
      char bad[260] = "phases A, B, C in turn";
      for (int k = 0; k < 3; k++) {
        PhaseState ps[3] = {on[0], on[1], on[2]};
        ps[k] = st.st;
        stm32_writeDutyCycle6PWM(0.3, 0.5, 0.7, ps, params);
        read();
        bool g = (x[k].high > 0) == st.high && (x[k].low > 0) == st.low;
        const double u[3] = {0.3, 0.5, 0.7};
        for (int j = 0; j < 3; j++) if (j != k) g &= x[j].both == 0 && fabs((x[j].high + 1 - x[j].low) / 2 - u[j]) < 0.002;
        if (!g && good) snprintf(bad, sizeof bad, "phase %c: %s", 'A' + k, text);
        good &= g;
      }
      check(good, named(st.what), "%s", bad);
    }
    stm32_writeDutyCycle6PWM(0.3, 0.5, 0.7, on, params);
    read();
    check(fabs((x[0].high + 1 - x[0].low) / 2 - 0.3) < 0.002 && fabs((x[2].high + 1 - x[2].low) / 2 - 0.7) < 0.002, named("phases on again"), "%s", text);
  }
}
#endif

void setup() {
  Serial.begin(115200);
#ifdef HAVE_STM32
  if ((int)sim_cfg("group", 50) == 50) timerChoice(); else timerOutputs();
#else
  check(true, "STM32 driver", "noted: this library version has no stm32_searchtimers.cpp, its STM32 code is not tested");
#endif
  Serial.println("DONE");
  sim_end();
}
void loop() {}
