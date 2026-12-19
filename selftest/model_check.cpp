// Sanity checks of the motor model (sim/model/plant.cpp) against hand formulas, with the perfect board settings of
// the suite (no dead time, ideal bus, no sense noise):
//   1. locked rotor, DC vector on phase A: the current settles at V / R with the time constant L / R
//   2. ideal FOC on the true angle, constant q voltage, no load: the speed settles where the back-EMF and the
//      friction balance the voltage (kv in the SimpleFOC convention)
//   3. then the driver off: the rotor slows down as J dw/dt = -B w - tc
//   4. without friction, the no-load speed follows kv (SimpleFOC convention)
// and of the stepper model (sim/model/stepper.cpp):
//   5. locked by the holding torque: coil A current settles at V / R with the time constant L / R, the rotor stays
//      on the full step, a small load moves it by the angle where the holding torque balances it
//   6. ideal FOC on the true angle, constant q voltage: speed where back-EMF, resistance and friction balance
//   7. coil bridges off: the current decays to zero
// Exit code 0 when every check is within its tolerance.
#include "plant.h"
#include "stepper.h"
#include <cmath>
#include <cstdio>

static int fails = 0;
static void check(const char* what, double got, double want, double rel) {
  const bool ok = std::fabs(got - want) <= rel * std::fabs(want);
  printf("%s  %-60s got %.6g, expected %.6g (+- %.1f %%)\n", ok ? "PASS" : "FAIL", what, got, want, rel * 100);
  fails += !ok;
}

static PlantParams perfect() {
  PlantParams p;
  p.vbus = 12; p.cbus = 0; p.td = 0; p.tsw = 0; p.coss = 0; p.noise = 0;
  p.R = 5; p.Ld = p.Lq = 2e-3; p.kv = 100; p.pp = 11; p.J = 1e-4; p.tc = 0.002; p.B = 1e-5; p.fpwm = 25000;
  return p;
}

int main() {
  {  // 1. locked rotor: phase A voltage d * vbus with duties 0.5 + d, 0.5 - d / 2, 0.5 - d / 2
    PlantParams p = perfect();
    p.locked = true;
    Plant m(p);
    const double d = 0.05, V = d * p.vbus;
    m.setDuty(0.5 + d, 0.5 - d / 2, 0.5 - d / 2);
    m.setEnabled(true);
    const double tau = p.Ld / p.R;
    m.advance(tau);
    double a, b, c;
    m.phaseCurrents(a, b, c);
    check("locked rotor: phase A current after one L/R", a, V / p.R * (1 - std::exp(-1.0)), 0.02);
    m.advance(20 * tau);
    m.phaseCurrents(a, b, c);
    check("locked rotor: phase A current settled, V / R", a, V / p.R, 0.005);
    check("locked rotor: phase B current, -V / 2R", b, -V / p.R / 2, 0.005);
  }
  {  // 2. ideal FOC, Uq constant on the true angle
    PlantParams p = perfect();
    Plant m(p);
    m.setEnabled(true);
    const double Uq = 3;
    for (int k = 0; k < 400000; k++) {  // 4 s in 10 us steps
      const double th = m.th, al = -std::sin(th) * Uq, be = std::cos(th) * Uq;
      const double ua = al, ub = -0.5 * al + std::sqrt(3) / 2 * be, uc = -0.5 * al - std::sqrt(3) / 2 * be;
      m.setDuty(0.5 + ua / p.vbus, 0.5 + ub / p.vbus, 0.5 + uc / p.vbus);
      m.advance(10e-6);
    }
    // psi from kv (SimpleFOC convention: kv rpm per volt of the line-to-line peak), torque Kt = 1.5 pp psi
    const double psi = 1 / (p.kv * std::sqrt(3) * 0.104719755) / p.pp, kt = 1.5 * p.pp * psi;
    // steady state: Uq = R iq + we psi, Kt iq = tc + B w (L di/dt = 0, id ~ 0)
    const double w = (Uq * kt - p.R * p.tc) / (p.R * p.B + kt * p.pp * psi);
    check("no load, Uq 3 V: speed", m.w, w, 0.01);
    check("no load, Uq 3 V: q current", m.iq, (p.tc + p.B * w) / kt, 0.03);
    // 3. coast down from there with the driver off: J dw/dt = -B w - tc
    m.setEnabled(false);
    const double w0 = m.w, T = 0.5;
    m.advance(T);
    const double a = p.B / p.J, wt = (w0 + p.tc / p.B) * std::exp(-a * T) - p.tc / p.B;
    check("coast down 0.5 s, driver off", m.w, wt, 0.01);
  }
  {  // 4. kv rule without friction: no-load speed = kv [rpm/V] x Uq x sqrt(3) (Uq: phase peak, sqrt 3 Uq: line peak)
    PlantParams p = perfect();
    p.tc = 0; p.B = 0;
    Plant m(p);
    m.setEnabled(true);
    const double Uq = 2;
    for (int k = 0; k < 400000; k++) {
      const double th = m.th, al = -std::sin(th) * Uq, be = std::cos(th) * Uq;
      m.setDuty(0.5 + al / p.vbus, 0.5 + (-0.5 * al + std::sqrt(3) / 2 * be) / p.vbus,
                0.5 + (-0.5 * al - std::sqrt(3) / 2 * be) / p.vbus);
      m.advance(10e-6);
    }
    check("no friction, Uq 2 V: speed = kv x sqrt(3) Uq (rad/s)", m.w, p.kv * std::sqrt(3) * Uq * 0.104719755, 0.01);
  }
  {  // 5. stepper, coil A on: holding position
    StepperParams p;
    p.R = 1.5; p.L = 2.8e-3; p.kt = 0.17; p.det = 0.01; p.pp = 50; p.J = 1e-5; p.B = 1e-5; p.tc = 0.002;
    StepperPlant m(p);
    const double d = 0.15, V = d * p.vbus, tau = p.L / p.R;
    m.setCoils(d, 0);
    m.setCoilEnable(3);
    m.advance(tau + 1.0 / p.fpwm);  // the duty is applied at the first PWM update event (t = 0)
    double a, b;
    m.coilCurrents(a, b);
    check("stepper: coil A current after one L/R", a, V / p.R * (1 - std::exp(-(tau + 1.0 / p.fpwm) / tau)), 0.02);
    m.advance(0.5);
    m.coilCurrents(a, b);
    check("stepper: coil A current settled, V / R", a, V / p.R, 0.005);
    check("stepper: rotor stays on the full step (electrical angle 0, +- 0.01 rad)", m.elAngle() + 1, 1, 0.01);
    // field turned to 0.4 electrical rad: the rotor follows to where the holding torque kt I sin(0.4 - e) balances
    // the detent det sin(4 e) (the dry friction stops it up to tc / (kt I) ~ 0.01 rad earlier)
    m.setCoils(d * std::cos(0.4), d * std::sin(0.4));
    m.advance(0.5);
    double e = 0.4;
    for (int k = 0; k < 50; k++) e = 0.4 - std::asin(p.det * std::sin(4 * e) / (p.kt * V / p.R));
    check("stepper: field at 0.4 el. rad, rotor angle (holding vs detent)", m.elAngle(), e, 0.04);
  }
  {  // 6. stepper, ideal FOC: Uq = R iq + kt w, kt iq = tc + B w
    StepperParams p;
    p.R = 1.5; p.L = 2.8e-3; p.kt = 0.17; p.det = 0; p.pp = 50; p.J = 1e-5; p.B = 1e-5; p.tc = 0.002;
    p.fpwm = 100000;  // duties written every 10 us: applied without a PWM period of delay
    StepperPlant m(p);
    m.setCoilEnable(3);
    const double Uq = 3;
    for (int k = 0; k < 200000; k++) {  // 2 s in 10 us steps
      const double e = m.elAngle();
      m.setCoils(-std::sin(e) * Uq / p.vbus, std::cos(e) * Uq / p.vbus);
      m.advance(10e-6);
    }
    // with the coil inductance: vd = 0 = R id - we L iq, Uq = R iq + we L id + kt w (we = pp w)
    double w = (Uq * p.kt - p.R * p.tc) / (p.R * p.B + p.kt * p.kt);
    for (int k = 0; k < 50; k++) {
      const double iq = (p.tc + p.B * w) / p.kt, X = p.pp * w * p.L;
      w = (Uq - p.R * iq - X * X * iq / p.R) / p.kt;
    }
    check("stepper: ideal FOC, Uq 3 V: speed", m.w, w, 0.02);
    check("stepper: ideal FOC, Uq 3 V: q current", m.iq(), (p.tc + p.B * w) / p.kt, 0.05);
    // 7. bridges off: the coil currents go to zero within a few L / R
    m.setCoilEnable(0);
    m.advance(0.01);
    double a, b;
    m.coilCurrents(a, b);
    check("stepper: bridges off, coil currents zero after 10 ms", std::fabs(a) + std::fabs(b) + 1, 1, 1e-9);
  }
  printf("%s\n", fails ? "model check FAILED" : "model check passed");
  return fails ? 1 : 0;
}
