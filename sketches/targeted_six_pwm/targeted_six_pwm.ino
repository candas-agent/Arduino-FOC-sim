// Targeted tests of BLDCDriver6PWM (suite/targeted.py, docs/targeted.md): what the library's driver class and its
// modulation ask of the six MOSFETs, seen on the simulated power stage (sim_leg). The low level below the class is the
// simulator's (sim/hal.cpp), with the dead time made by the timer or by the code (six_pwm_software); the low level of
// an STM32 is in sketches/targeted_stm32. One group (sim_cfg "group") per run; every check of the group runs:
//   CHECK <ok|FAIL> <name> | <detail>
#include <SimpleFOC.h>
#include <stdarg.h>
#include "sim_truth.h"

static const float SUPPLY = 12, DEAD_ZONE = 0.05f;
static const long FREQ = 20000;
static BLDCDriver6PWM driver(5, 7, 6, 11, 9, 12, 8);
static BLDCMotor motor(11);
static bool software;

static void check(bool ok, const char* name, const char* fmt, ...) {
  char detail[300], line[400];
  va_list ap;
  va_start(ap, fmt);
  vsnprintf(detail, sizeof detail, fmt, ap);
  va_end(ap);
  snprintf(line, sizeof line, "CHECK %s %s | %s", ok ? "ok" : "FAIL", name, detail);
  Serial.println(line);
}
static void settle() { delayMicroseconds(3 * 1000000L / FREQ); }  // the duties are applied at the next PWM period

struct Legs {
  SimLeg x[3];
  Legs() { for (int k = 0; k < 3; k++) x[k] = sim_leg(k); }
  bool off(int k) const { return x[k].high == 0 && x[k].low == 0; }
  char text[160];
  const char* str() {
    snprintf(text, sizeof text, "high/low sides on: A %.3f/%.3f, B %.3f/%.3f, C %.3f/%.3f of the period", x[0].high, x[0].low,
             x[1].high, x[1].low, x[2].high, x[2].low);
    return text;
  }
};
// leg k is driven at this duty: the two sides share the period around it, less the dead time on each side
static double lost() { return DEAD_ZONE * (software ? 0.5 : 1); }
static bool driven(const SimLeg& x, double duty) {
  return fabs(x.high - (duty - lost())) < 1e-4 && fabs(x.low - (1 - duty - lost())) < 1e-4;
}

static void outputs() {
  Legs a;
  check(a.off(0) && a.off(1) && a.off(2), "after init, before enable: all off", "%s", a.str());
  driver.enable();
  settle();
  Legs b;
  bool ok = true;
  for (int k = 0; k < 3; k++) ok &= b.x[k].high == 0 && b.x[k].low > 0.9;
  check(ok, "enable: the three low sides on", "%s", b.str());
  const double d[4][3] = {{0.2, 0.5, 0.8}, {0.8, 0.2, 0.5}, {0.5, 0.8, 0.2}, {0.1, 0.9, 0.3}};
  for (auto& u : d) {
    driver.setPwm(u[0] * SUPPLY, u[1] * SUPPLY, u[2] * SUPPLY);
    settle();
    Legs c;
    char name[60];
    snprintf(name, sizeof name, "duties %.1f %.1f %.1f", u[0], u[1], u[2]);
    check(driven(c.x[0], u[0]) && driven(c.x[1], u[1]) && driven(c.x[2], u[2]), name, "%s", c.str());
    // dead_zone is a share of the PWM period, given to the driver before init with the PWM frequency
    const double want = lost() / FREQ;
    snprintf(name, sizeof name, "dead time at %.1f %.1f %.1f", u[0], u[1], u[2]);
    check(fabs(c.x[0].dead - want) < 1e-9 && fabs(c.x[1].dead - want) < 1e-9 && fabs(c.x[2].dead - want) < 1e-9, name,
          "A %.0f, B %.0f, C %.0f ns, expected %.0f", c.x[0].dead * 1e9, c.x[1].dead * 1e9, c.x[2].dead * 1e9, want * 1e9);
  }
  driver.voltage_limit = 6;
  driver.setPwm(9, 3, 0);
  settle();
  Legs l;
  check(driven(l.x[0], 0.5) && driven(l.x[1], 0.25), "voltage limit", "%s", l.str());
  driver.voltage_limit = SUPPLY;
  driver.setPwm(6, 0, 0);
  delay(20);
  const double before = sim_truth().ia;
  driver.disable();
  settle();
  Legs e;
  check(e.off(0) && e.off(1) && e.off(2), "disable: all off", "%s", e.str());
  delay(20);
  const SimTruth t = sim_truth();
  check(before > 0.5 && fabs(t.ia) + fabs(t.ib) + fabs(t.ic) < 1e-3, "disable: the current stops",
        "A %.3f A before; after: A %.4f, B %.4f, C %.4f A", before, t.ia, t.ib, t.ic);
  driver.enable();
  driver.setPwm(6, 6, 6);
  settle();
  Legs g;
  check(driven(g.x[0], 0.5) && driven(g.x[1], 0.5) && driven(g.x[2], 0.5), "enabled again", "%s", g.str());
}

static void phaseStates() {
  driver.enable();
  const PhaseState on = PhaseState::PHASE_ON;
  const struct { PhaseState s; const char* name; bool high, low; } kinds[] = {
      {PhaseState::PHASE_OFF, "off", false, false}, {PhaseState::PHASE_HI, "high side only", true, false},
      {PhaseState::PHASE_LO, "low side only", false, true}};
  const double u[3] = {0.3, 0.5, 0.7};
  for (int k = 0; k < 3; k++)
    for (auto& s : kinds) {
      driver.setPhaseState(k == 0 ? s.s : on, k == 1 ? s.s : on, k == 2 ? s.s : on);
      driver.setPwm(u[0] * SUPPLY, u[1] * SUPPLY, u[2] * SUPPLY);
      settle();
      Legs c;
      bool ok = (c.x[k].high > 0) == s.high && (c.x[k].low > 0) == s.low;
      for (int j = 0; j < 3; j++) if (j != k) ok &= driven(c.x[j], u[j]);
      char name[60];
      snprintf(name, sizeof name, "phase %c %s", 'A' + k, s.name);
      check(ok, name, "%s", c.str());
      if (s.s == PhaseState::PHASE_OFF) {
        delay(20);
        const SimTruth t = sim_truth();
        const double i = k == 0 ? t.ia : k == 1 ? t.ib : t.ic, other = k == 0 ? t.ib : t.ia;
        snprintf(name, sizeof name, "phase %c off: no current in it", 'A' + k);
        check(fabs(i) < 0.01 && fabs(other) > 0.05, name, "%.4f A in it, %.3f A in another phase", i, other);
      }
    }
  driver.setPhaseState(on, on, on);
  driver.setPwm(u[0] * SUPPLY, u[1] * SUPPLY, u[2] * SUPPLY);
  settle();
  Legs c;
  check(driven(c.x[0], u[0]) && driven(c.x[1], u[1]) && driven(c.x[2], u[2]), "phases on again", "%s", c.str());
  // a board without enable pin (the pin stays on): the phase states alone must switch the six MOSFETs off
  driver.enable_pin = NOT_SET;
  driver.disable();
  settle();
  Legs e;
  check(e.off(0) && e.off(1) && e.off(2), "disable without enable pin: all off", "%s", e.str());
  driver.enable();
  settle();
  Legs f;
  check(f.x[0].low > 0.9 && f.x[1].low > 0.9 && f.x[2].low > 0.9, "enable without enable pin: the three low sides on", "%s", f.str());
}

// Trapezoidal modulation: over one electrical turn, the phase whose sine is near zero floats, and the two others push the
// current where the voltage vector is asked
static void trapezoidal() {
  driver.enable();
  motor.linkDriver(&driver);
  motor.voltage_limit = 6;
  const float uq = 3;
  for (int m = 0; m < 2; m++) {
    motor.foc_modulation = m ? FOCModulationType::Trapezoid_150 : FOCModulationType::Trapezoid_120;
    const char* mod = m ? "Trapezoid_150" : "Trapezoid_120";
    int bad_off = 0, bad_dir = 0, floating = 0, n = 0;
    double first_off = NAN, first_dir = NAN, worst = 0;
    int seen = 0;
    for (int deg = 2; deg < 360; deg += 5) {
      const double th = deg * M_PI / 180;
      motor.setPhaseVoltage(uq, 0, th);
      settle();
      Legs c;
      double s[3], v[3];
      int off = -1, noff = 0;
      for (int k = 0; k < 3; k++) {
        s[k] = -sin(th - k * 2 * M_PI / 3);  // phase voltage of a pure q voltage
        v[k] = (c.x[k].high + 1 - c.x[k].low) / 2;
        if (c.off(k)) { off = k; noff++; }
      }
      n++;
      floating += noff > 0;
      if (off >= 0) seen |= 1 << off;
      // 120: always one phase, the smallest sine; 150: the same one, at half of the angles. Where its steps start is a
      // choice of the library: on the angle (within 15 degrees), or up to 30 degrees ahead or behind
      int small = 0;
      for (int k = 1; k < 3; k++) if (fabs(s[k]) < fabs(s[small])) small = k;
      if (noff > 1 || (m == 0 && noff != 1) || (noff && off != small)) { bad_off++; if (std::isnan(first_off)) first_off = deg; }
      if (off >= 0) v[off] = 0;
      double mean = 0;
      for (int k = 0; k < 3; k++) if (k != off) mean += v[k] / (3 - noff);
      for (int k = 0; k < 3; k++) v[k] = k == off ? 0 : v[k] - mean;
      const double al = (2 * v[0] - v[1] - v[2]) / 3, be = (v[1] - v[2]) / sqrt(3.0);
      const double err = remainder(atan2(be, al) - (th + M_PI / 2), 2 * M_PI) * 180 / M_PI;
      if (fabs(err) > fabs(worst)) worst = err;
      if (!(fabs(err) <= 30.1)) { bad_dir++; if (std::isnan(first_dir)) first_dir = deg; }
    }
    char name[80];
    snprintf(name, sizeof name, "%s: the right phase floats", mod);
    check(!bad_off && seen == 7 && floating == (m ? n / 2 : n), name, "wrong at %d of %d angles (first %.0f degrees); a phase floats at %d", bad_off, n, first_off, floating);
    snprintf(name, sizeof name, "%s: direction of the voltage", mod);
    check(!bad_dir, name, "wrong at %d of %d angles (first %.0f degrees), worst error %.1f degrees", bad_dir, n, first_dir, worst);
  }
  // the 6PWM driver keeps the phase states: a sine modulation chosen after a trapezoidal one needs its three phases
  motor.enabled = 1;  // as after motor.enable(): a disabled motor must keep its phases off
  motor.foc_modulation = FOCModulationType::Trapezoid_120;
  motor.setPhaseVoltage(uq, 0, 0.1);
  motor.foc_modulation = FOCModulationType::SinePWM;
  motor.setPhaseVoltage(uq, 0, 0.1);
  settle();
  Legs c;
  check(!c.off(0) && !c.off(1) && !c.off(2), "SinePWM after Trapezoid_120: three phases on", "%s", c.str());
}

void setup() {
  Serial.begin(115200);
  software = sim_cfg("six_pwm_software", 0) != 0;
  driver.voltage_power_supply = SUPPLY;
  driver.pwm_frequency = FREQ;
  driver.dead_zone = DEAD_ZONE;
  const int ok = driver.init();
  settle();
  check(ok, "init", "returned %d", ok);
  if (ok) {
    sim_load(1000);  // rotor held
    const int g = (int)sim_cfg("group", 40);
    if (g == 40) outputs(); else if (g == 41) phaseStates(); else trapezoidal();
  }
  Serial.println("DONE");
  sim_end();
}
void loop() {}
