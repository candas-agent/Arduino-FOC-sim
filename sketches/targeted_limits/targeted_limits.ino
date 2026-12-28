// The basic functions and controllers of the library with extreme values: 0, tiny, huge, infinite, NaN
// (suite/targeted.py, docs/targeted.md). No motor turns. One group (sim_cfg "group") per run; same output as
// sketches/targeted_math: CHECK <ok|FAIL> <function>[: what] [<kind of value>] | <detail>
//
// What fails: a wrong result for an input that has a right one, a conversion to an integer that does not hold it (the
// result depends on the processor), a read outside a table, a controller that does not recover from one bad input.
// What is only noted ("noted: ..."): what comes out for an input without a right answer (NaN, infinity).
//
// The library is compiled with -fsanitize=bounds,float-cast-overflow for this sketch; the two functions the compiler
// then calls are below.
#include <SimpleFOC.h>
#include <float.h>
#include <setjmp.h>
#include <stdarg.h>
#include "sim_truth.h"

// ------------------------------------------------------------------------- what the compiler reports at run time
struct Where { const char* file; uint32_t line, column; };  // the first member of what both functions receive
static char cast_at[100], table_at[100];
static jmp_buf out;
static bool can_jump = false;
static void place(char* to, const void* data) {
  const Where* w = (const Where*)data;
  const char* name = strrchr(w->file, '/');
  snprintf(to, 100, "%s:%u", name ? name + 1 : w->file, (unsigned)w->line);
}
extern "C" void __ubsan_handle_float_cast_overflow(void* data, void*) { if (!cast_at[0]) place(cast_at, data); }
extern "C" void __ubsan_handle_out_of_bounds(void* data, void*) {
  place(table_at, data);
  if (can_jump) longjmp(out, 1);  // the read itself could crash the program
}
// calls f; false when it was stopped at a read outside a table
template <class F> static bool guarded(F f) {
  cast_at[0] = table_at[0] = 0;
  can_jump = true;
  if (!setjmp(out)) f();
  can_jump = false;
  return !table_at[0];
}

static void check(bool ok, const char* name, const char* fmt, ...) {
  char detail[300], line[400];
  va_list ap;
  va_start(ap, fmt);
  vsnprintf(detail, sizeof detail, fmt, ap);
  va_end(ap);
  snprintf(line, sizeof line, "CHECK %s %s | %s", ok ? "ok" : "FAIL", name, detail);
  Serial.println(line);
}

// ------------------------------------------------------------------------- one function, one kind of value
static double off(double a, double b) { return a - b; }
static double off_angle(double a, double b) { return remainder(a - b, 2 * M_PI); }

struct Probe {
  const char *function, *kind;
  long n = 0, bad = 0;
  char first[240] = "", note[200] = "";
  Probe(const char* function, const char* kind) : function(function), kind(kind) {}
  void fail(const char* fmt, ...) {
    if (bad++) return;
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(first, sizeof first, fmt, ap);
    va_end(ap);
  }
  // an input that has a right answer
  template <class F> void value(double in, F f, double want, double tol, double (*diff)(double, double) = off) {
    volatile float r = 0;
    n++;
    if (!guarded([&]() { r = f(); })) return fail("%.9g: reads outside a table at %s", in, table_at);
    if (cast_at[0]) return fail("%.9g: converted to an integer that cannot hold it at %s, the result depends on the processor", in, cast_at);
    if (!(fabs(diff(r, want)) <= tol)) fail("%.9g: %.9g, %.9g expected", in, (double)r, want);
  }
  // an input without a right answer: only a read outside a table fails
  template <class F> void any(const char* in, F f) {
    volatile float r = 0;
    n++;
    if (!guarded([&]() { r = f(); })) return fail("%s: reads outside a table at %s", in, table_at);
    const size_t l = strlen(note);
    snprintf(note + l, sizeof note - l, "%s%s gives %.6g%s", l ? "; " : "", in, (double)r,
             cast_at[0] ? " (depends on the processor)" : "");
  }
  ~Probe() {
    char name[120];
    snprintf(name, sizeof name, "%s [%s]", function, kind);
    if (bad) check(false, name, "%ld of %ld values wrong, first: %s", bad, n, first);
    else if (note[0]) check(true, name, "noted: %s", note);
    else check(true, name, "%ld values", n);
  }
};

static const float INF = INFINITY, NOT = NAN;

static void trig() {
  // float inputs: the right answer is the one of the float really given
  struct Fn { const char* name; float (*f)(float); double (*want)(double); };
  const Fn fns[] = {{"_sin", [](float a) { return _sin(a); }, [](double a) { return sin(a); }},
                    {"_cos", [](float a) { return _cos(a); }, [](double a) { return cos(a); }},
                    {"_sincos, sine", [](float a) { float s, c; _sincos(a, &s, &c); return s; }, [](double a) { return sin(a); }},
                    {"_sincos, cosine", [](float a) { float s, c; _sincos(a, &s, &c); return c; }, [](double a) { return cos(a); }}};
  for (const Fn& fn : fns) {
    auto at = [&](Probe& p, float a, double tol) { p.value(a, [&]() { return fn.f(a); }, fn.want(a), tol); };
    { Probe p(fn.name, "usual"); for (int k = 1; k < 1000; k++) at(p, k * _2PI / 1000, 5e-4); }
    { Probe p(fn.name, "0"); at(p, 0.0f, 5e-4); at(p, -0.0f, 5e-4); }
    { Probe p(fn.name, "sector limit");
      for (int k = 0; k <= 12; k++) for (int s = -1; s <= 1; s++) {
        const float a = k * _PI_6;
        if (k || s >= 0) at(p, s ? nextafterf(a, s * INF) : a, 5e-4);
      } }
    { Probe p(fn.name, "small"); for (float a : {FLT_TRUE_MIN, FLT_MIN, 1e-9f, 1e-4f}) at(p, a, 5e-4); }
    { Probe p(fn.name, "negative"); for (int k = 1; k <= 1000; k++) at(p, -k * _2PI / 1000, 5e-4); }
    // the angle of a long run in open loop; the table step is 2 pi / 2^16 of a float with 24 bits
    { Probe p(fn.name, "large"); for (float a : {10.0f, 100.0f, 1e3f, 1e4f}) at(p, a, 5e-3); }
    { Probe p(fn.name, "very large"); for (float a : {5e5f, 1e6f, 1e7f}) at(p, a, 0.5); }
    { Probe p(fn.name, "infinite"); p.any("inf", [&]() { return fn.f(INF); }); p.any("-inf", [&]() { return fn.f(-INF); }); }
    { Probe p(fn.name, "NaN"); p.any("NaN", [&]() { return fn.f(NOT); }); }
  }
  auto atan = [](Probe& p, float y, float x) { p.value(y, [&]() { return _atan2(y, x); }, atan2(y, x), 1e-3, off_angle); };
  { Probe p("_atan2", "usual");
    for (int k = 0; k < 1000; k++) atan(p, 2 * sin(k * 2 * M_PI / 1000 + 1e-3), 2 * cos(k * 2 * M_PI / 1000 + 1e-3)); }
  { Probe p("_atan2", "one 0"); for (float v : {-1.0f, 1.0f, 1e-30f, 1e30f}) { atan(p, v, 0); atan(p, 0, v); } }
  { Probe p("_atan2", "0"); p.value(0, []() { return _atan2(0, 0); }, 0, M_PI); }  // any angle, but an angle
  { Probe p("_atan2", "small"); for (float v : {1e-30f, 1e-20f, 1e-9f}) for (int s = -1; s <= 1; s += 2) { atan(p, s * v, v); atan(p, v, -v); } }
  { Probe p("_atan2", "very large"); for (float v : {1e12f, 1e30f, FLT_MAX}) for (int s = -1; s <= 1; s += 2) { atan(p, s * v, v); atan(p, v, -1); } }
  { Probe p("_atan2", "infinite"); p.any("inf, 1", []() { return _atan2(INF, 1); }); p.any("inf, inf", []() { return _atan2(INF, INF); }); }
  { Probe p("_atan2", "NaN"); p.any("NaN, 1", []() { return _atan2(NOT, 1); }); }
}

// ------------------------------------------------------------------------- accuracy of the approximations: difference
// with the true functions (double precision) over the whole range they are used in. The limits are just above the errors
// of the method itself (docs/targeted.md): a real loss of accuracy fails. suite/targeted.py reads the numbers of the
// two lines (accuracy_values): keep their format.
struct Accuracy {
  const char *function, *unit, *input;
  double limit_largest, limit_mean;
  double largest = -1, at = 0, sum = 0;
  long n = 0;
  char stopped[160] = "";
  Accuracy(const char* function, const char* unit, const char* input, double limit_largest, double limit_mean)
    : function(function), unit(unit), input(input), limit_largest(limit_largest), limit_mean(limit_mean) {}
  // error(): difference with the true function, for the input x
  template <class F> void add(double x, F error) {
    volatile double e = 0;
    if (!guarded([&]() { e = fabs(error()); })) {
      e = INFINITY;
      snprintf(stopped, sizeof stopped, ", reads outside a table at %s", table_at);
    } else if (cast_at[0]) {
      e = INFINITY;
      snprintf(stopped, sizeof stopped, ", converted to an integer that cannot hold it at %s", cast_at);
    }
    const double v = std::isnan(e) ? (double)INFINITY : (double)e;
    if (v > largest) { largest = v; at = x; }
    sum += v;
    n++;
  }
  ~Accuracy() {
    char name[80];
    snprintf(name, sizeof name, "%s: largest error [accuracy]", function);
    check(largest <= limit_largest, name, "%.3g %s for %s = %.5g (limit %g)%s", largest, unit, input, at, limit_largest, stopped);
    snprintf(name, sizeof name, "%s: mean error [accuracy]", function);
    check(sum / n <= limit_mean, name, "%.3g %s, %ld values (limit %g)", sum / n, unit, n, limit_mean);
  }
};

static void accuracy() {
  // one turn, the range _normalizeAngle gives: 16 angles per step of the angle inside _sin (1/65536 turn)
  const long N = 1L << 20;
  struct Fn { const char* name; float (*f)(float); double (*want)(double); };
  const Fn fns[] = {{"_sin", [](float a) { return _sin(a); }, [](double a) { return sin(a); }},
                    {"_cos", [](float a) { return _cos(a); }, [](double a) { return cos(a); }},
                    {"_sincos, sine", [](float a) { float s, c; _sincos(a, &s, &c); return s; }, [](double a) { return sin(a); }},
                    {"_sincos, cosine", [](float a) { float s, c; _sincos(a, &s, &c); return c; }, [](double a) { return cos(a); }}};
  for (const Fn& fn : fns) {
    Accuracy acc(fn.name, "%", "angle [rad]", 0.018, 0.0055);  // % of the largest sine, 1
    for (long k = 0; k <= N; k++) {
      const float a = min((float)(k * 2 * M_PI / N), _2PI);
      acc.add(a, [&]() { return 100 * (fn.f(a) - fn.want(a)); });
    }
  }
  {  // every direction, with three lengths of the vector
    Accuracy acc("_atan2", "deg", "angle [rad]", 0.0125, 0.0042);
    for (long k = 0; k < N; k++) for (double length : {1e-3, 1.0, 1e3}) {
      const double a = -M_PI + (k + 0.5) * 2 * M_PI / N;
      const float y = length * sin(a), x = length * cos(a);
      acc.add(a, [&]() { return 180 / M_PI * off_angle(_atan2(y, x), atan2(y, x)); });
    }
  }
  {  // relative error; the method repeats itself at each power of 4: 1e-6 to 1e6 in 20 of them
    Accuracy acc("_sqrt", "%", "x", 3.5, 2.4);
    const long M = 50000;
    for (long k = 0; k < 20 * M; k++) {
      const float v = pow(4, -10 + (double)k / M);
      acc.add(v, [&]() { return 100 * (_sqrt(v) / sqrt((double)v) - 1); });
    }
  }
}

static void basic() {
  auto norm = [](Probe& p, float a) {
    // the library works modulo its own 2 pi, a float; 2 pi itself is allowed by its documentation
    p.value(a, [&]() { return _normalizeAngle(a); }, remainder(a, (double)_2PI), 1e-6,
            [](double r, double want) { return r < 0 || r > (double)_2PI ? NAN : remainder(r - want, (double)_2PI); });
  };
  { Probe p("_normalizeAngle", "usual"); for (int k = 1; k < 100; k++) norm(p, k * 0.0628f); }
  { Probe p("_normalizeAngle", "0"); norm(p, 0); norm(p, -0.0f); }
  { Probe p("_normalizeAngle", "sector limit"); for (int k = -3; k <= 3; k++) for (int s = -1; s <= 1; s++) norm(p, s ? nextafterf(k * _2PI, s * INF) : k * _2PI); }
  { Probe p("_normalizeAngle", "negative"); for (int k = 1; k < 200; k++) norm(p, -k * 0.0628f); }
  { Probe p("_normalizeAngle", "small"); for (float a : {FLT_TRUE_MIN, FLT_MIN, 1e-9f, 1e-7f}) { norm(p, a); norm(p, -a); } }
  { Probe p("_normalizeAngle", "large"); for (float a : {100.0f, 1e3f, 1e5f}) { norm(p, a); norm(p, -a); } }
  { Probe p("_normalizeAngle", "very large"); for (float a : {1e7f, 1e20f, FLT_MAX}) { norm(p, a); norm(p, -a); } }
  { Probe p("_normalizeAngle", "infinite"); p.any("inf", []() { return _normalizeAngle(INF); }); }
  { Probe p("_normalizeAngle", "NaN"); p.any("NaN", []() { return _normalizeAngle(NOT); }); }

  auto root = [](Probe& p, float v) { p.value(v, [&]() { return _sqrt(v); }, sqrt(v), 0.04 * sqrt(v)); };  // an approximation: 3.4 %
  { Probe p("_sqrt", "usual"); for (int k = 1; k < 1000; k++) root(p, k * 0.1f); }
  { Probe p("_sqrt", "0"); root(p, 0); }
  { Probe p("_sqrt", "small"); for (float v : {FLT_MIN, 1e-30f, 1e-9f, 1e-4f}) root(p, v); }
  { Probe p("_sqrt", "very large"); for (float v : {1e6f, 1e12f, 1e30f, FLT_MAX}) root(p, v); }
  { Probe p("_sqrt", "negative"); p.any("-1", []() { return _sqrt(-1.0f); }); }
  { Probe p("_sqrt", "infinite"); p.any("inf", []() { return _sqrt(INF); }); }
  { Probe p("_sqrt", "NaN"); p.any("NaN", []() { return _sqrt(NOT); }); }

  auto sign = [](Probe& p, float v, double want) { p.value(v, [&]() { return _sign(v); }, want, 0); };
  { Probe p("_sign", "usual"); sign(p, 1, 1); sign(p, 0.3f, 1); }
  { Probe p("_sign", "0"); sign(p, 0, 0); sign(p, -0.0f, 0); }
  { Probe p("_sign", "negative"); sign(p, -1, -1); sign(p, -0.3f, -1); }
  { Probe p("_sign", "small"); for (float v : {FLT_TRUE_MIN, 1e-30f}) { sign(p, v, 1); sign(p, -v, -1); } }
  { Probe p("_sign", "very large"); sign(p, FLT_MAX, 1); sign(p, -FLT_MAX, -1); }
  { Probe p("_sign", "infinite"); sign(p, INF, 1); sign(p, -INF, -1); }
  { Probe p("_sign", "NaN"); p.any("NaN", []() { volatile float v = NOT; return _sign(v); }); }

  auto round = [](Probe& p, float v, double want) { p.value(v, [&]() { return _round(v); }, want, 0); };
  { Probe p("_round", "usual"); round(p, 2.4f, 2); round(p, 2.5f, 3); round(p, 2.6f, 3); }
  { Probe p("_round", "0"); round(p, 0, 0); round(p, -0.0f, 0); }
  { Probe p("_round", "negative"); round(p, -2.4f, -2); round(p, -2.5f, -3); round(p, -2.6f, -3); }
  { Probe p("_round", "small"); round(p, 1e-30f, 0); round(p, -1e-30f, 0); }
  { Probe p("_round", "large"); round(p, 1e6f, 1e6); round(p, -1e6f, -1e6); round(p, 16777216, 16777216); }
  { Probe p("_round", "infinite"); p.any("inf", []() { volatile float v = INF; return _round(v); }); }
  { Probe p("_round", "NaN"); p.any("NaN", []() { volatile float v = NOT; return _round(v); }); }

  auto lim = [](Probe& p, float v, double want) { p.value(v, [&]() { return _constrain(v, -2.0f, 3.0f); }, want, 0); };
  { Probe p("_constrain", "usual"); lim(p, 1, 1); lim(p, 3, 3); lim(p, -2, -2); lim(p, 3.5f, 3); }
  { Probe p("_constrain", "0"); lim(p, 0, 0); }
  { Probe p("_constrain", "negative"); lim(p, -1, -1); lim(p, -2.5f, -2); }
  { Probe p("_constrain", "small"); lim(p, FLT_MIN, FLT_MIN); lim(p, -FLT_MIN, -FLT_MIN); }
  { Probe p("_constrain", "very large"); lim(p, FLT_MAX, 3); lim(p, -FLT_MAX, -2); }
  { Probe p("_constrain", "infinite"); lim(p, INF, 3); lim(p, -INF, -2); }
  { Probe p("_constrain", "NaN"); p.any("NaN", []() { volatile float v = NOT; return _constrain(v, -2.0f, 3.0f); }); }
}

// the voltage of setPhaseVoltage from the duty cycles; the limits of the sectors one float step at a time
static void modulation() {
  static BLDCMotor m(7);
  static BLDCDriver3PWM d(9, 5, 6, 8);
  d.voltage_power_supply = 12;
  d.voltage_limit = 8;
  d.init();
  m.linkDriver(&d);
  struct Mode { FOCModulationType type; const char* name; double tol; };
  const Mode modes[] = {{FOCModulationType::SinePWM, "SinePWM, extreme angle", 0.01},
                        {FOCModulationType::SpaceVectorPWM, "SpaceVectorPWM, extreme angle", 0.01},
                        {FOCModulationType::Trapezoid_120, "Trapezoid_120, extreme angle", M_PI / 6 + 0.01},
                        {FOCModulationType::Trapezoid_150, "Trapezoid_150, extreme angle", M_PI / 6 + 0.01}};
  for (const Mode& mo : modes) {
    m.foc_modulation = mo.type;
    auto dir = [&](float th) {
      m.setPhaseVoltage(2, 0, th);
      return (float)atan2((d.dc_b - d.dc_c) / sqrt(3.0), (2 * d.dc_a - d.dc_b - d.dc_c) / 3);
    };
    auto at = [&](Probe& p, float th) { p.value(th, [&]() { return dir(th); }, (double)th + M_PI / 2, mo.tol, off_angle); };
    { Probe p(mo.name, "sector limit");
      for (int k = 0; k <= 24; k++) { float th = k * (_PI_6 / 2); for (int s = 0; s < 8; s++) { at(p, th); th = nextafterf(th, INF); } } }
    { Probe p(mo.name, "negative");
      for (int k = -24; k < 0; k++) { float th = k * (_PI_6 / 2); for (int s = 0; s < 8; s++) { at(p, th); th = nextafterf(th, -INF); } } }
    { Probe p(mo.name, "small"); for (float a : {FLT_TRUE_MIN, 1e-30f, 1e-9f}) at(p, a); }
    { Probe p(mo.name, "large"); at(p, 100); at(p, 1e3f); }
    { Probe p(mo.name, "infinite"); p.any("inf", [&]() { return dir(INF); }); }
    { Probe p(mo.name, "NaN"); p.any("NaN", [&]() { return dir(NOT); }); }
    { Probe p(mo.name, "after NaN");  // nothing of a bad call must be left in the next one
      guarded([&]() { m.setPhaseVoltage(2, 0, NOT); });
      at(p, 1); }
  }
}

// One bad input, then normal ones: how many calls until the output is a number, and the same as without it
template <class C> static void recovers(const char* name, const char* kind, C make, float bad, float input, double tol, long calls) {
  auto good = make(), hit = make();
  for (int k = 0; k < 10; k++) { good(input); hit(input); }
  good(input);
  const float at_once = hit(bad);
  long wrong = 0, last = 0;
  double a = 0, b = 0;
  for (long k = 1; k <= calls; k++) {
    a = good(input);
    b = hit(input);
    if (!(fabs(b) <= FLT_MAX)) { wrong++; last = k; }
  }
  char full[120];
  snprintf(full, sizeof full, "%s: one bad input [%s]", name, kind);
  if (last == calls) check(false, full, "%g once: the output is still %g after %ld normal inputs", bad, b, calls);
  else if (!(fabs(a - b) <= tol)) check(false, full, "%g once: %g after %ld normal inputs, %g without it", bad, b, calls, a);
  else check(true, full, "noted: %g gives %g, then %ld calls without a valid output", bad, at_once, wrong);
}

static void state() {
  auto make_pid = []() { return PIDController(0.5, 10, 0.001, 0, 5, 1e-3f); };
  auto make_ramp = []() { return PIDController(0.5, 10, 0, 1000, 5, 1e-3f); };
  auto make_lpf = []() { return LowPassFilter(0.005f, 1e-3f); };
  struct Bad { const char* kind; float v; };
  for (const Bad& b : {Bad{"very large", 1e30f}, Bad{"infinite", INF}, Bad{"NaN", NOT}}) {
    // the normal inputs drive the PID to its other limit: something left of the bad one shows
    recovers("PID", b.kind, make_pid, b.v, -1, 1e-3, 2000);
    recovers("PID with a ramp", b.kind, make_ramp, b.v, -1, 1e-3, 2000);
    recovers("low-pass", b.kind, make_lpf, b.v, 1, 1e-3, 2000);
  }
  PIDController p = make_pid();
  p(NOT);
  p.reset();
  const double o = p(0);
  check(fabs(o) < 1e-6, "PID: reset() after a bad input [NaN]", "output %g with no error", o);
  // the smallest and largest numbers, without a bad one
  PIDController q = make_pid();
  double worst = 0;
  for (float e : {0.0f, -0.0f, FLT_TRUE_MIN, -FLT_TRUE_MIN, FLT_MAX, -FLT_MAX, FLT_MAX}) { const double r = q(e); worst = std::isnan(r) ? r : max(worst, fabs(r)); }
  check(worst <= 5, "PID: within its limit [very large]", "largest output %g (limit 5)", worst);
}

void setup() {
  Serial.begin(115200);
  switch ((int)sim_cfg("group", 0)) {
    case 10: trig(); break;
    case 11: basic(); break;
    case 12: modulation(); break;
    case 13: state(); break;
    case 14: accuracy(); break;
  }
  Serial.println("DONE");
  sim_end();
}
void loop() {}
