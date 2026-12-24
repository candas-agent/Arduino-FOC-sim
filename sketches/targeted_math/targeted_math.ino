// Targeted tests of the control calculations of the library, without a motor (suite/targeted.py, docs/targeted.md):
// Clarke and Park transforms, modulation, PID and low-pass filter, each on a grid of inputs, against the textbook
// formula computed here in double precision. The basic functions of foc_utils (_sin, _normalizeAngle...) are only
// used through them. One group (sim_cfg "group") per run; same output as sketches/targeted:
//   CHECK <ok|FAIL> <function>[: what] [<kind of value>] | <detail>
// Every check of the group runs: they do not depend on each other. The report has one row per function and one column
// per kind of value (the kinds below).
#include <SimpleFOC.h>
#include <stdarg.h>
#include "sim_truth.h"

static void check(bool ok, const char* name, const char* fmt, ...) {
  char detail[300], line[400];
  va_list ap;
  va_start(ap, fmt);
  vsnprintf(detail, sizeof detail, fmt, ap);
  va_end(ap);
  snprintf(line, sizeof line, "CHECK %s %s | %s", ok ? "ok" : "FAIL", name, detail);
  Serial.println(line);
}
// kind of value of a point; a point that is of several kinds counts for the first of this list
enum Kind { BACK, LARGE, ZERO, LIMIT, TURNS, NEGATIVE, SMALL, USUAL, KINDS };
static const char* const kind_name[KINDS] = {"negative angle", "large", "0", "sector limit", "several turns", "negative", "small", "usual"};

// worst error over a grid, and where it is; a NaN is the worst of all
struct Worst1 {
  double err = 0;
  long n = 0;
  char at[160] = "";
};
struct Worst {
  Worst1 kinds[KINDS];
  void add(Kind kind, double e, const char* fmt, ...) {
    Worst1& w = kinds[kind];
    w.n++;
    e = fabs(e);
    if (std::isnan(w.err) || !(std::isnan(e) || e > w.err)) return;
    w.err = e;
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(w.at, sizeof w.at, fmt, ap);
    va_end(ap);
  }
  void report(const char* name, double tol, const char* what) {
    for (int k = KINDS - 1; k >= 0; k--) {
      const Worst1& w = kinds[k];
      if (!w.n) continue;
      char full[160];
      snprintf(full, sizeof full, "%s [%s]", name, kind_name[k]);
      check(w.err <= tol, full, "%s: worst error %.4g (tolerance %.3g) over %ld points%s%s", what, w.err, tol, w.n,
            w.at[0] ? ", at " : "", w.at);
    }
  }
};

// a current sense whose readings are given by the test
struct FakeSense : CurrentSense {
  PhaseCurrent_s now = {0, 0, 0};
  FakeSense() { driver_type = DriverType::BLDC; pinA = pinB = pinC = 1; }
  int init() override { return 1; }
  PhaseCurrent_s getPhaseCurrents() override { return now; }
};

static const double S3 = sqrt(3.0);
struct Abc { double a, b, c; };
static Abc phases(double id, double iq, double th) {
  const double al = id * cos(th) - iq * sin(th), be = id * sin(th) + iq * cos(th);
  return {al, -al / 2 + S3 / 2 * be, -al / 2 - S3 / 2 * be};
}
// electrical angles over -2..+2 turns: every multiple of 7.5 degrees (0, 2 pi and every sector limit) and 1e-4 rad
// on both sides of it
template <class F> static void angles(F f) {
  for (int k = -96; k <= 96; k++) for (int s = -1; s <= 1; s++) f(k * M_PI / 24 + s * 1e-4);
}

// kind of an electrical angle: negative (apart: _sin() of the library is wrong there on an ARM processor), exactly 0, on or
// next to a multiple of 30 degrees, beyond one turn
static Kind angle_kind(double th) {
  if (th < 0) return BACK;
  if (th == 0) return ZERO;
  if (fabs(remainder(th, M_PI / 6)) < 2e-4) return LIMIT;
  return fabs(th) > 2 * M_PI ? TURNS : USUAL;
}

// two or three sensors, initialised by the library, so that it knows which phases are measured
struct FakeInline : InlineCurrentSense {
  PhaseCurrent_s now = {0, 0, 0};
  FakeInline(bool a, bool b, bool c) : InlineCurrentSense(100.0f, a ? 14 : _NC, b ? 15 : _NC, c ? 16 : _NC) { init(); }
  PhaseCurrent_s getPhaseCurrents() override { return now; }
};

static void clarke() {
  const char* sets[4] = {"three sensors", "sensors A B", "sensors A C", "sensors B C"};
  for (int set = 0; set < 4; set++) {
    FakeInline cs(set != 3, set != 2, set != 1);
    Worst w, zero;
    for (double amp : {0.01, 1.0, 40.0}) angles([&](double th) {
      const Abc i = phases(0, amp, th + 0.0123);  // no phase at exactly 0
      cs.now = {(float)(set == 3 ? 0 : i.a), (float)(set == 2 ? 0 : i.b), (float)(set == 1 ? 0 : i.c)};
      const ABCurrent_s r = cs.getABCurrents(cs.now);
      w.add(amp > 1 ? LARGE : amp < 1 ? SMALL : USUAL, hypot(r.alpha - i.a, r.beta - (i.a + 2 * i.b) / S3) / amp, "%g A, %.4f rad", amp, th);
    });
    char name[80];
    snprintf(name, sizeof name, "Clarke, %s", sets[set]);
    w.report(name, 1e-5, "alpha, beta relative to the current");
    // one measured phase reads exactly 0 while current flows in the two others
    for (int k = 0; k < 3; k++) {
      if ((set == 1 && k == 2) || (set == 2 && k == 1) || (set == 3 && k == 0)) continue;  // not measured
      Abc i = {k == 0 ? 0. : 1., k == 1 ? 0. : k == 0 ? 1. : -1., k == 2 ? 0. : -1.};
      cs.now = {(float)(set == 3 ? 0 : i.a), (float)(set == 2 ? 0 : i.b), (float)(set == 1 ? 0 : i.c)};
      const ABCurrent_s r = cs.getABCurrents(cs.now);
      zero.add(ZERO, hypot(r.alpha - i.a, r.beta - (i.a + 2 * i.b) / S3), "phase %c = 0, 1 A in the others", 'A' + k);
    }
    snprintf(name, sizeof name, "Clarke, %s: a measured phase", sets[set]);
    zero.report(name, 1e-5, "alpha, beta [A]");
  }
  FakeInline cs(true, true, true);
  Worst w;  // with three sensors, an error common to the three readings must cancel (all three are used)
  angles([&](double th) {
    const Abc i = phases(0, 1, th + 0.0123);
    cs.now = {(float)(i.a + 0.2), (float)(i.b + 0.2), (float)(i.c + 0.2)};
    const ABCurrent_s r = cs.getABCurrents(cs.now);
    w.add(USUAL, hypot(r.alpha - i.a, r.beta - (i.a + 2 * i.b) / S3), "%.4f rad", th);
  });
  w.report("Clarke, three sensors: same 0.2 A error on each", 1e-5, "alpha, beta [A]");
}

// hybrid stepper (two coils on a 3PWM driver, leg C is the common return): alpha and beta are the currents of legs A, B
static void hybrid_currents() {
  const char* sets[4] = {"three sensors", "sensors A B", "sensors A C", "sensors B C"};
  for (int set = 0; set < 4; set++) {
    FakeInline cs(set != 3, set != 2, set != 1);
    cs.driver_type = DriverType::Hybrid;
    auto error = [&](double a, double b) {
      cs.now = {(float)(set == 3 ? 0 : a), (float)(set == 2 ? 0 : b), (float)(set == 1 ? 0 : -a - b)};
      const ABCurrent_s r = cs.getABCurrents(cs.now);
      return hypot(r.alpha - a, r.beta - b);
    };
    Worst w, zero;
    for (double amp : {0.01, 1.0, 40.0}) angles([&](double th) {
      const double t = th + 0.0123;  // no phase at exactly 0
      w.add(amp > 1 ? LARGE : amp < 1 ? SMALL : USUAL, error(amp * cos(t), amp * sin(t)) / amp, "%g A, %.4f rad", amp, th);
    });
    char name[80];
    snprintf(name, sizeof name, "Hybrid stepper currents, %s", sets[set]);
    w.report(name, 1e-5, "alpha, beta relative to the current");
    for (int k = 0; k < 3; k++) {
      if ((set == 1 && k == 2) || (set == 2 && k == 1) || (set == 3 && k == 0)) continue;  // not measured
      zero.add(ZERO, error(k == 0 ? 0 : 1, k == 1 ? 0 : k == 0 ? 1 : -1), "phase %c = 0, 1 A in the others", 'A' + k);
    }
    snprintf(name, sizeof name, "Hybrid stepper currents, %s: a measured phase", sets[set]);
    zero.report(name, 1e-5, "alpha, beta [A]");
  }
}
static void park() {
  FakeSense cs;
  Worst w, dc, sign;
  for (double id : {-1.0, 0.0, 2.0}) for (double iq : {-3.0, -0.1, 0.1, 3.0}) angles([&](double th) {
    const Abc i = phases(id, iq, th);
    cs.now = {(float)i.a, (float)i.b, (float)i.c};
    const DQCurrent_s r = cs.getFOCCurrents((float)th);
    const double amp = hypot(id, iq);
    const Kind kind = angle_kind(th) == USUAL && iq < 0 ? NEGATIVE : angle_kind(th);
    w.add(kind, hypot(r.d - id, r.q - iq) / amp, "id %g, iq %g, %.4f rad", id, iq, th);
    const double m = cs.getDCCurrent((float)th);
    dc.add(kind, (fabs(m) - amp) / amp, "id %g, iq %g, %.4f rad", id, iq, th);
    sign.add(kind, (m > 0) == (iq > 0) ? 0 : 1, "id %g, iq %g, %.4f rad", id, iq, th);
  });
  w.report("Park (getFOCCurrents)", 2e-3, "d, q relative to the current");
  dc.report("getDCCurrent: magnitude", 6e-2, "relative to the current");  // _sqrt may be an approximation
  sign.report("getDCCurrent: sign of iq", 0, "wrong sign = 1");
}

// voltage vector really applied (from the duty cycles) and the duty cycles
struct Out { double al, be, lo, hi; };
static Out apply(BLDCMotor& m, BLDCDriver3PWM& d, double uq, double ud, double th) {
  m.setPhaseVoltage(uq, ud, th);
  const double k = d.voltage_power_supply, a = d.dc_a, b = d.dc_b, c = d.dc_c;
  return {k * (2 * a - b - c) / 3, k * (b - c) / S3, min(a, min(b, c)), max(a, max(b, c))};
}
static void modulation() {
  BLDCMotor m(7);
  BLDCDriver3PWM d(9, 5, 6, 8);
  d.voltage_power_supply = 12;
  d.voltage_limit = 8;  // below the supply: the limit of the driver is the one that counts
  d.init();
  m.linkDriver(&d);
  struct Mode { FOCModulationType type; int centered; const char* name; double linear; };
  const Mode modes[] = {{FOCModulationType::SinePWM, 1, "SinePWM centered", 0.5},
                        {FOCModulationType::SinePWM, 0, "SinePWM pulled to 0", 1 / S3},
                        {FOCModulationType::SpaceVectorPWM, 1, "SpaceVectorPWM centered", 1 / S3},
                        {FOCModulationType::SpaceVectorPWM, 0, "SpaceVectorPWM pulled to 0", 1 / S3}};
  char name[100];
  for (const Mode& mo : modes) {
    m.foc_modulation = mo.type;
    m.modulation_centered = mo.centered;
    const double umax = mo.linear * d.voltage_limit;
    Worst v, center, range, dir, low;
    for (double f : {0.02, 0.5, 0.995}) for (double el = 0; el < 6.2; el += M_PI / 4) angles([&](double th) {
      const double uq = f * umax * cos(el), ud = f * umax * sin(el);
      const Out o = apply(m, d, uq, ud, th);
      const double al = ud * cos(th) - uq * sin(th), be = ud * sin(th) + uq * cos(th);
      const Kind kind = angle_kind(th) != USUAL ? angle_kind(th) : uq < -1e-9 ? NEGATIVE : f < 0.1 ? SMALL : USUAL;
      v.add(kind, hypot(o.al - al, o.be - be) / umax, "Uq %.2f, Ud %.2f V, %.4f rad", uq, ud, th);
      const double mid = (o.lo + o.hi) / 2 * d.voltage_power_supply;
      if (!mo.centered) center.add(kind, o.lo, "Uq %.2f, Ud %.2f V, %.4f rad", uq, ud, th);
      else if (mo.type == FOCModulationType::SpaceVectorPWM) center.add(kind, mid - d.voltage_limit / 2, "Uq %.2f, Ud %.2f V, %.4f rad", uq, ud, th);
    });
    snprintf(name, sizeof name, "%s: voltage vector", mo.name);
    v.report(name, 3e-3, "relative to the limit");
    snprintf(name, sizeof name, "%s: centering", mo.name);  // no point for SinePWM centered: no line
    center.report(name, 1e-3, mo.centered ? "middle of the phases from limit / 2 [V]" : "lowest duty cycle from 0");
    for (double f : {1.05, 1.5, 3.0, 100.0}) for (int s = -1; s <= 1; s += 2) angles([&](double th) {
      const double uq = s * f * umax;
      const Kind kind = th < 0 ? BACK : LARGE;
      const Out o = apply(m, d, uq, 0, th);
      const double top = d.voltage_limit / d.voltage_power_supply;
      range.add(kind, std::isnan(o.lo + o.hi) ? NAN : max(0.0, max(-o.lo, o.hi - top)), "Uq %.1f V, %.4f rad", uq, th);
      dir.add(kind, remainder(atan2(o.be, o.al) - (th + s * M_PI / 2), 2 * M_PI), "Uq %.1f V, %.4f rad", uq, th);
      low.add(kind, max(0.0, 1 - hypot(o.al, o.be) / umax), "Uq %.1f V, %.4f rad", uq, th);
    });
    snprintf(name, sizeof name, "%s: duty cycles within 0 and the limit", mo.name);
    range.report(name, 1e-6, "outside by");
    snprintf(name, sizeof name, "%s: direction of the voltage", mo.name);
    // deep in saturation the phases are at 0 or the limit: 6 directions when centered (half a step: 30 deg), 3
    // when pulled to 0 (the two upper phases are both clipped: 60 deg)
    dir.report(name, (mo.centered ? M_PI / 6 : M_PI / 3) + 0.01, "[rad]");
    snprintf(name, sizeof name, "%s: at least the linear maximum", mo.name);
    low.report(name, 5e-3, "missing, relative");
  }
  // Trapezoid_150: the voltage leads by 0 to 30 deg, 15 on average (its 12 steps are placed as the 6 of _120)
  const Mode trap[] = {{FOCModulationType::Trapezoid_120, 1, "Trapezoid_120", M_PI / 6},
                       {FOCModulationType::Trapezoid_150, 1, "Trapezoid_150", M_PI / 6},
                       {FOCModulationType::Trapezoid_120, 0, "Trapezoid_120 pulled to 0", M_PI / 6},
                       {FOCModulationType::Trapezoid_150, 0, "Trapezoid_150 pulled to 0", M_PI / 6}};
  for (const Mode& mo : trap) {
    m.foc_modulation = mo.type;
    m.modulation_centered = mo.centered;
    Worst dir;
    for (int s = -1; s <= 1; s += 2) angles([&](double th) {
      const Out o = apply(m, d, s * 2, 0, th);
      dir.add(angle_kind(th) == USUAL && s < 0 ? NEGATIVE : angle_kind(th), hypot(o.al, o.be) < 0.1 ? M_PI : remainder(atan2(o.be, o.al) - (th + s * M_PI / 2), 2 * M_PI),
              "Uq %d V, %.4f rad%s", s * 2, th, hypot(o.al, o.be) < 0.1 ? ", no voltage" : "");
    });
    snprintf(name, sizeof name, "%s: direction of the voltage within 30 deg", mo.name);
    dir.report(name, mo.linear + 0.01, "[rad]");
  }
}

static void pid() {
  {
    PIDController p(2, 0, 0, 0, 5, 1e-3f);
    Worst w;
    for (double e : {-100.0, -2.5, -1.0, 0.0, 1e-6, 1.0, 2.5, 100.0}) w.add(e == 0 ? ZERO : fabs(e) > 50 ? LARGE : e < 0 ? NEGATIVE : e < 1e-3 ? SMALL : USUAL, p(e) - max(-5.0, min(5.0, 2 * e)), "error %g", e);
    w.report("PID, P and output limit", 1e-6, "output");
  }
  {
    PIDController p(0, 10, 0, 0, 5, 1e-3f);
    Worst w;
    for (int k = 1; k <= 400; k++) w.add(USUAL, p(1) - 10 * 1e-3 * (k - 0.5), "step %d", k);
    w.report("PID, integral: constant error", 1e-3, "output");
    double o = 0;  // P and D are 0: the output is the integral
    for (int k = 0; k < 5000; k++) o = p(1);
    check(fabs(o - 5) < 1e-3, "PID, integral: stops at the limit [large]", "%.4f after 5 s of saturation (limit 5)", o);
    for (int k = 0; k < 500; k++) o = p(-1);
    check(fabs(o) < 0.05, "PID, integral: leaves the limit without delay [large]", "%.4f, 0.5 s after the error reversed (0 expected)", o);
    p.reset();
    o = p(0);
    check(fabs(o) < 1e-6, "PID, reset [usual]", "output %.4g after reset() with no error", o);
  }
  {
    PIDController p(0, 0, 0.01, 0, 100, 1e-3f);
    p(0);
    const float a = p(1), b = p(1);
    check(fabs(a - 10) < 1e-4 && fabs(b) < 1e-4, "PID, derivative [usual]", "%.4f on a step of 1 (10 expected), then %.4f (0 expected)", a, b);
  }
  {
    PIDController p(10, 0, 0, 1000, 100, 1e-3f);
    Worst w;
    double prev = 0;
    for (int k = 0; k < 60; k++) {
      const double o = p(k < 20 ? 5 : -5), want = k < 20 ? min(50.0, prev + 1) : max(-50.0, prev - 1);
      w.add(k < 20 ? USUAL : NEGATIVE, o - want, "step %d", k);
      prev = want;
    }
    w.report("PID, output ramp", 1e-3, "output");
  }
  {  // sampling time measured with micros()
    PIDController p(0, 10, 0, 0, 100);
    p(0);
    const double t0 = sim_truth().t;
    double o = 0;
    for (int k = 0; k < 500; k++) { delayMicroseconds(100 + (k % 7) * 50); o = p(1); }
    const double want = 10 * (sim_truth().t - t0);
    check(fabs(o - want) < 0.01 * want, "PID, measured sampling time [usual]", "integral %.4f, %.4f expected from the elapsed time", o, want);
  }
  {  // enable() of a motor resets its controllers: the time it was disabled must not count
    PIDController p(0, 10, 0, 0, 100);
    p(0);
    delay(400);
    p.reset();
    delayMicroseconds(100);
    const double o = p(1);
    check(fabs(o) < 0.02, "PID, first output after 0.4 s without a call and reset() [usual]", "integral %.4f, 0.0005 expected: 100 us since reset()", o);
  }
}

static void filter() {
  for (int measured = 0; measured < 2; measured++) {
    LowPassFilter f = measured ? LowPassFilter(0.05f) : LowPassFilter(0.05f, 1e-4f);
    f(0);
    double y = 0;
    const double t0 = sim_truth().t;
    long k = 0;
    while ((measured ? sim_truth().t - t0 : k * 1e-4) < 0.05) { if (measured) delayMicroseconds(100); y = f(1); k++; }
    check(fabs(y - (1 - exp(-1))) < 0.005, measured ? "low-pass, measured sampling time: step after Tf [usual]" : "low-pass, fixed sampling time: step after Tf [usual]",
          "%.4f after one time constant (0.632 expected)", y);
    for (k = 0; k < 10000; k++) { if (measured) delayMicroseconds(100); y = f(1); }
    check(fabs(y - 1) < 1e-3, measured ? "low-pass, measured sampling time: final value [usual]" : "low-pass, fixed sampling time: final value [usual]", "%.5f for an input of 1", y);
  }
  for (int measured = 0; measured < 2; measured++) {  // a new filter, first called 1 ms later
    LowPassFilter fresh = measured ? LowPassFilter(0.05f) : LowPassFilter(0.05f, 1e-4f);
    delay(1);
    const float first = fresh(10);
    check(fabs(first - 10) < 1e-3, measured ? "low-pass, measured sampling time: first output [usual]" : "low-pass, fixed sampling time: first output [usual]",
          "%.4f for a first input of 10 (the filter must not start from 0)", first);
  }
  LowPassFilter f(0.05f);
  f(1);
  delay(1000);
  const float y = f(7);
  check(fabs(y - 7) < 1e-6, "low-pass, first call after a pause [usual]", "%.4f for an input of 7 after 1 s without a call (no old value left)", y);
}

void setup() {
  Serial.begin(115200);
  switch ((int)sim_cfg("group", 0)) {
    case 0: clarke(); hybrid_currents(); break;
    case 1: park(); break;
    case 2: modulation(); break;
    case 3: pid(); break;
    case 4: filter(); break;
  }
  Serial.println("DONE");
  sim_end();
}
void loop() {}
