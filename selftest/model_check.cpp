// Sanity checks of the motor model (sim/model/plant.cpp) against hand formulas, with the perfect board settings of
// the suite (no dead time, ideal bus, no sense noise):
//   1. locked rotor, DC vector on phase A: the current settles at V / R with the time constant L / R
//   2. ideal FOC on the true angle, constant q voltage, no load: the speed settles where the back-EMF and the
//      friction balance the voltage (kv in the SimpleFOC convention)
//   3. then the driver off: the rotor slows down as J dw/dt = -B w - tc
//   4. without friction, the no-load speed follows kv (SimpleFOC convention)
// and of the stepper model (sim/model/stepper.cpp):
//   5. locked by the holding torque: coil A current settles at V / R with the time constant L / R, the rotor stays
//      on the full step, a small load moves it by the angle where the holding torque balances it. With a dead time,
//      each leg that switches takes td x fpwm x vbus: one for a coil on an H-bridge, two on a three phase driver
//   6. ideal FOC on the true angle, constant q voltage: speed where back-EMF, resistance and friction balance
//   7. coil bridges off: the current decays to zero
// and of the battery and MOSFET temperatures (sim/model/power.h), locked rotor, DC vector on phase A:
//   8. battery current from the power balance, bus voltage behind the resistance of the battery
//   9. protection board: opens after its delay, the bus empties; a charge fault leaves the discharge possible
//  10. braking with a battery that takes no current: the energy of the rotor goes into the capacitor
//  11. MOSFET losses and steady temperatures against the data sheet formulas
// and of the low-side current sense, locked rotor, DC vector on phase A:
//  12. reading of a shunt whose low side is on long enough, not settled, off too early, and in the dead time
// and of the driver off at high speed (the back-EMF is higher than the bus voltage: the body diodes rectify it):
//  13. speed and largest current against the same circuit in ngspice; bus capacitor charged by it; stepper coils
//  14. energy of the bus while the motor is driven: copper losses + mechanical work, nothing else
// and of the edges of a leg, locked rotor, mean voltage of the node:
//  15. unequal dead times (tasym): each current sign loses its own dead time; charge of the bootstrap diode (qboot)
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

// mean node voltage of phase A in steady state, current of phase A about amps (sign included)
static double nodeA(const PlantParams& p, double amps, double duty) {
  Plant m(p);
  const double d = amps * p.R / p.vbus;
  m.setDuty(duty, duty - 1.5 * d, duty - 1.5 * d);
  m.setEnabled(true);
  m.advance(0.05);
  return m.vper[0];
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
  for (int hybrid = 0; hybrid < 2; hybrid++) {  // 5b. dead time, coil A on, currents well over the ripple: each leg that switches takes td x fpwm x vbus
    StepperParams p;                            // one leg of an H-bridge; legs A and C of a three phase driver. The current of coil B stays within the few mA of the change of side
    p.R = 1.5; p.L = 2.8e-3; p.td = 1e-6; p.vbus = 12; p.fpwm = 25000; p.hybrid = hybrid;
    StepperPlant m(p);
    m.setCoils(.25, 0);
    m.setCoilEnable(3);
    m.advance(0.5);
    double a, b;
    m.coilCurrents(a, b);
    check(hybrid ? "stepper: dead time, three phase driver, coil A: 3 V less twice 0.3 V" : "stepper: dead time, H-bridge, coil A: 3 V less 0.3 V", a, (3 - .3 * (1 + hybrid)) / p.R, 0.005);
    check("stepper: dead time, coil B at 0 V stays under 6 mA", std::max(1., std::fabs(b) / .006), 1, 1e-9);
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
  {  // 8, 9. locked rotor, phase A leg at duty 0.5 + d, 36 V battery
    PlantParams p = perfect();
    p.locked = true; p.vbus = 36; p.cbus = 1e-3; p.rsup = 0.15; p.isink = 1000; p.R = 0.155; p.Ld = p.Lq = 0.4e-3;
    p.rds = 0; p.fpwm = 16000;
    const double d = 0.1;
    // phase voltage d x vb: Ia = d vb / R, power 1.5 d vb Ia = vb x i, and vb = 36 - rsup i
    auto start = [&](Plant& m) { m.setDuty(0.5 + d, 0.5 - d / 2, 0.5 - d / 2); m.setEnabled(true); };
    const double g = 1.5 * d * d / p.R;  // i = g vb
    const double vb = p.vbus / (1 + g * p.rsup), ib = g * vb;
    {
      Plant m(p);
      start(m);
      m.advance(0.1);
      const double q = m.isup_acc;
      m.advance(0.1);
      check("battery: bus voltage under load", m.vb, vb, 0.005);
      check("battery: current from the power balance", (m.isup_acc - q) / 0.1, ib, 0.01);
      check("battery: nothing trips without limits", m.bms.trip + 1, 1, 1e-9);
    }
    p.bms.idis = 0.8 * ib; p.bms.tdis = 0.02;
    {
      PlantParams q = p;
      q.fpwm = 100000;  // little PWM ripple: at 16 kHz it goes back under the limit at each period and delays the cut
      Plant m(q);
      start(m);
      m.advance(0.2);
      check("protection board: discharge fault", m.bms.trip, Bms::DIS, 1e-9);
      // the current, 1 - exp(-t R / L), passes 0.8 of its end value at ln(5) L / R, then the delay runs
      check("protection board: time of the cut", m.bms.t_trip, p.bms.tdis + std::log(5.0) * p.Ld / p.R, 0.03);
      check("protection board: the bus is empty (+ 1 V)", m.vb + 1, 1, 0.05);
    }
    {  // the class alone, 200 A pulses against 120 A during 0.3 ms: same decisions as an ngspice circuit of such a board
      BmsParams b;
      b.idis2 = 120; b.tdis2 = 0.3e-3;
      auto cut = [&](double on, double off) {  // time of the cut [s], 0: none, for pulses of `on` s, `off` s apart
        Bms board;
        for (int k = 0; k < 5000; k++) board.step(1e-6, (k + 1) * 1e-6, std::fmod(k * 1e-6, on + off) < on ? 200 : 0, 36, b);
        return board.t_trip;
      };
      check("protection board: short circuit cut after its delay", cut(1, 0), b.tdis2, 0.01);
      check("protection board: a peak shorter than the delay does not cut", cut(0.2e-3, 1) + 1, 1, 1e-9);
      check("protection board: a break starts the delay again", cut(0.2e-3, 0.1e-3) + 1, 1, 1e-9);
    }
    p.bms.idis = 0; p.bms.vmax = 30; p.bms.tvmax = 0.02;  // a charge fault: the load goes on
    {
      Plant m(p);
      start(m);
      m.advance(0.2);
      check("protection board: voltage fault", m.bms.trip, Bms::VMAX, 1e-9);
      check("protection board: still discharges after a charge fault", m.vb, vb, 0.005);
    }
  }
  {  // 10. free rotor turning, three low sides on: no energy goes back; then braked with a duty that boosts into the bus
    PlantParams p = perfect();
    p.vbus = 36; p.cbus = 1e-3; p.rsup = 0.15; p.isink = 0; p.R = 0.155; p.Ld = p.Lq = 0.4e-3; p.kv = 17.17; p.pp = 15;
    p.J = 5.8e-3; p.tc = 0; p.B = 0; p.rds = 0; p.fpwm = 100000;
    Plant m(p);
    m.w = 40;
    m.setEnabled(true);
    const double psi = 1 / (p.kv * std::sqrt(3) * 0.104719755) / p.pp, I = -10;
    double heat = 0;
    for (int k = 0; k < 6000; k++) {  // current -10 A on the true angle: proportional controller + back-EMF
      const double we = m.w * p.pp, uq = p.R * I + we * psi + 5 * (I - m.iq), ud = -we * p.Lq * I - 5 * m.id;
      const double th = m.th + we * 10e-6, al = ud * std::cos(th) - uq * std::sin(th), be = ud * std::sin(th) + uq * std::cos(th);
      m.setDuty(0.5 + al / m.vb, 0.5 + (-0.5 * al + std::sqrt(3) / 2 * be) / m.vb, 0.5 + (-0.5 * al - std::sqrt(3) / 2 * be) / m.vb);
      const double a0 = m.i2_acc;
      m.advance(10e-6);
      heat += 1.5 * p.R * (m.i2_acc - a0);
    }
    const double kin = 0.5 * p.J * (40 * 40 - m.w * m.w), ind = 0.75 * p.Ld * (m.id * m.id + m.iq * m.iq);
    check("braking into the capacitor: bus voltage", m.vb, std::sqrt(36 * 36 + 2 * (kin - heat - ind) / p.cbus), 0.01);
    check("braking: the battery gave and took nothing (+ 1 As)", m.isup_acc + 1, 1, 0.01);
    p.vbr = 40;
    Plant c(p);
    c.w = 40;
    c.setEnabled(true);
    c.vb = c.vc = 45;  // above the breakdown voltage: clamped, the energy above goes into the MOSFETs
    c.advance(10e-6);
    check("breakdown: the bus is clamped", c.vb, 40, 0.001);
    check("breakdown: energy", c.e_av, 0.5 * p.cbus * (45 * 45 - 40 * 40), 0.01);
  }
  {  // brake resistor: the bus capacitor alone, charged above the threshold, discharges into it down to the hysteresis
    PlantParams p = perfect();
    p.vbus = 36; p.cbus = 1e-3; p.rsup = 0.15; p.isink = 0; p.rbrake = 2; p.vbrake = 40; p.vbrake_hyst = 1;
    p.supply_open = true; p.fpwm = 100000;
    Plant m(p);
    m.vb = m.vc = 50;
    m.advance(0.2e-3);
    check("brake resistor: discharge of the capacitor", m.vb, 50 * std::exp(-0.2e-3 / (p.rbrake * p.cbus)), 0.002);
    m.advance(5e-3);
    check("brake resistor: opens at the threshold minus the hysteresis", m.vb, 39, 0.002);
    check("brake resistor: energy", m.e_brake, 0.5 * p.cbus * (50 * 50 - m.vb * m.vb), 0.005);
  }
  {  // 11. losses: leg A conducts I = d V / R, + = to the motor, its high side for 0.5 + d of the time and its low side
     // for the rest; the high side switches under full voltage twice per period, the low side takes over without loss
    PlantParams p = perfect();
    p.locked = true; p.vbus = 36; p.R = 0.155; p.Ld = p.Lq = 2e-3; p.rds = 0.006; p.fpwm = 16000;
    p.heat.on = true; p.heat.rds_tc = 0; p.heat.cj = 1e-4; p.heat.cc = 1e-3; p.heat.cs = 5e-3;  // small: settles soon
    const double d = 0.1, I = d * p.vbus / (p.R + p.rds);
    Plant m(p);
    m.setDuty(0.5 + d, 0.5 - d / 2, 0.5 - d / 2);
    m.setEnabled(true);
    m.advance(0.5);
    const double e0 = m.heat.e[0], e1 = m.heat.e[1];
    m.advance(0.1);
    const HeatParams& q = p.heat;
    const double hi = I * I * p.rds * (0.5 + d) + p.fpwm * p.vbus * (I * (q.ton + q.toff) / 2 + q.qrr), lo = I * I * p.rds * (0.5 - d);
    check("MOSFET: power of the high side of leg A", (m.heat.e[0] - e0) / 0.1, hi, 0.02);
    check("MOSFET: power of the low side of leg A", (m.heat.e[1] - e1) / 0.1, lo, 0.02);
    double sum = 0;
    for (double x : m.heat.e) sum += x;
    const double s0 = sum;
    m.advance(0.1);
    sum = 0;
    for (double x : m.heat.e) sum += x;
    const double sink = q.tamb + (sum - s0) / 0.1 * q.rsa;
    check("MOSFET: heatsink temperature", m.heat.ts, sink, 0.01);
    check("MOSFET: junction temperature of the hottest", m.heat.hottest(), sink + hi * (q.rjc + q.rcs), 0.01);
  }
  {  // 12. leg A at duty D: its low side is on for (1 - D) Ts / 2 before and after the middle of the period
    PlantParams p = perfect();
    p.locked = true; p.adc_shunt = p.adc3 = true; p.fpwm = 20000; p.adc_tconv = 1e-6; p.tset = 0.5e-6; p.adc_off = -2;
    auto reading = [&](double D, int k, double td = 0) {  // conversion k on leg A: legs given in another order
      PlantParams q = p;
      q.td = td;
      q.adc_tsamp = k * 1e-6; q.adc_tconv = 0;  // the sample ends k us after the middle
      Plant m(q);
      m.setDuty(D, D - 0.1, D - 0.1);
      m.setEnabled(true);
      m.advance(20e-3 + 40e-6);
      return std::vector<double>{m.adc_last[0], m.adc_true[0]};
    };
    auto r = reading(0.6, 2);
    check("low-side sense: long time, reads the true current", r[0], r[1], 0.001);
    r = reading(0.96, 0);  // low side on for 1 us before the sample: two time constants, from -2 A
    check("low-side sense: not settled", r[0], -2 + (r[1] + 2) * (1 - std::exp(-2)), 0.001);
    r = reading(0.96, 2);  // off 1 us after the middle, sample at 2 us
    check("low-side sense: low side off before the sample", r[0], -2 + (r[1] + 2) * (1 - std::exp(-4)) * std::exp(-2), 0.001);
    p.tset = 0;
    r = reading(0.93, 2, 0.5e-6);  // off at 1.75 us, high side on at 2.25 us: the body diode still carries the current
    check("low-side sense: dead time, current out of the leg", r[0], r[1], 0.001);
    r = reading(1.0, 0);
    check("low-side sense: duty cycle 1", r[0], -2, 0.001);
  }
  {  // 13. wheel hub turned at 80 rad/s, driver off: line-to-line back-EMF peak 44 V on a 26 V bus
    PlantParams p = perfect();
    p.vbus = 26; p.R = 0.155; p.Ld = p.Lq = 0.4e-3; p.kv = 17.17; p.pp = 15; p.J = 5.8e-3; p.tc = 0.17; p.B = 3e-3;
    auto coast = [&](Plant& m) {
      double most = 0;
      m.w = 80;
      for (int k = 0; k < 10000; k++) {
        double i[3];
        m.advance(1e-5);
        m.phaseCurrents(i[0], i[1], i[2]);
        for (double x : i) most = std::max(most, std::fabs(x));
      }
      return most;
    };
    {
      Plant m(p);
      const double most = coast(m);
      check("driver off at 80 rad/s: speed after 0.1 s (ngspice)", m.w, 48.62, 0.01);
      check("driver off at 80 rad/s: largest phase current (ngspice)", most, 21.8, 0.02);
    }
    p.cbus = 1e-3; p.isink = 0; p.rsup = 0.15;  // a supply that takes nothing back
    {
      Plant m(p);
      coast(m);
      // no current any more: the capacitor is at the largest line-to-line back-EMF there was with it, less two diodes
      const double emf = m.w / (p.kv * 0.104719755);
      check("driver off: the capacitor is above the back-EMF, less two diodes", m.vb > emf - 2 * p.vf, 1, 1e-9);
      check("driver off: bus voltage", m.vb, 43.4, 0.01);
      check("driver off: the supply took nothing (+ 1 As)", m.isup_acc + 1, 1, 0.001);
    }
    StepperParams s;
    s.R = 1.5; s.L = 2.8e-3; s.kt = 0.17; s.det = 0; s.pp = 50; s.J = 1; s.B = 0; s.tc = 0; s.vbus = 12;
    for (double emf : {13.0, 40.0}) {  // speed held by the inertia: below, then above 12 V + 2 diodes
      StepperPlant m(s);
      m.w = emf / s.kt;
      double most = 0;
      for (int k = 0; k < 2000; k++) {
        double a, b;
        m.advance(1e-5);
        m.coilCurrents(a, b);
        most = std::max(most, std::max(std::fabs(a), std::fabs(b)));
      }
      check(emf < 13.6 ? "stepper: bridges off below the bus voltage: no current" : "stepper: bridges off above the bus voltage: current",
            most > 0, emf > 13.6, 1e-9);
    }
  }
  {  // 14. drone motor at high speed, ideal FOC: energy taken from the bus over 0.5 s
    PlantParams p = perfect();
    p.vbus = 16; p.R = 0.06; p.Ld = p.Lq = 15e-6; p.kv = 1700; p.pp = 7; p.J = 1e-5; p.tc = 2e-4; p.B = 1e-7; p.fpwm = 50000;
    p.th0 = 0.35;
    Plant m(p);
    m.setEnabled(true);
    double in = 0, copper = 0, work = 0;
    for (int k = 0; k < 50000; k++) {
      const double th = m.th + m.w * p.pp * 20e-6, al = -std::sin(th) * 1.5, be = std::cos(th) * 1.5;
      m.setDuty(0.5 + al / p.vbus, 0.5 + (-0.5 * al + std::sqrt(3) / 2 * be) / p.vbus, 0.5 + (-0.5 * al - std::sqrt(3) / 2 * be) / p.vbus);
      const double q = m.isup_acc, i2 = m.i2_acc, w = m.w;
      m.advance(20e-6);
      if (k < 25000) continue;
      in += (m.isup_acc - q) * p.vbus;
      copper += 1.5 * (p.R + p.rds) * (m.i2_acc - i2);
      work += (p.tc + p.B * w) * w * 20e-6 + p.J / 2 * (m.w * m.w - w * w);  // friction and speed
    }
    check("energy from the bus = copper losses + mechanical work", in, copper + work, 0.005);
  }
  {  // 15. locked rotor, 3 A in or out of leg A, no drop in the MOSFETs and diodes
    PlantParams p = perfect();
    p.locked = true; p.vf = 0; p.rds = 0; p.R = 1; p.td = 1e-6; p.tasym = 0.3e-6;
    const double k = p.vbus * p.fpwm;
    check("unequal dead times, current out of the leg: 0.7 us lost", 6 - nodeA(p, 3, 0.5), 0.7e-6 * k, 0.01);
    check("unequal dead times, current into the leg: 1.3 us gained", nodeA(p, -3, 0.5) - 6, 1.3e-6 * k, 0.01);
    p.tasym = 0; p.qboot = 0.3e-6;  // charge gone in 0.3 uC / |i| (i: read in the model), within the dead time of 1 us
    Plant m(p);
    m.setDuty(0.5, 0.95, 0.95); m.setEnabled(true); m.advance(0.05);
    double a, b, c;
    m.phaseCurrents(a, b, c);
    check("bootstrap diode charge: rising edge later by q / i", (6 + 1e-6 * k - m.vper[0]) / k, 0.3e-6 / -a, 0.05);
  }
  {  // 16. start angle with cogging: the friction holds the rotor where it is, a stronger cogging pulls it into a detent
    PlantParams p = perfect();
    p.locked = false; p.pp = 15; p.cog = 0.004; p.ncog = 1; p.tc = 0.177; p.th0 = 1;
    check("start angle kept: cogging below the friction", Plant(p).th, 1, 1e-9);
    p.tc = 0;
    check("no friction: nearest detent, half a turn away", Plant(p).th, M_PI * p.pp, 1e-9);
  }
  for (bool asym : {false, true}) {  // 17. node capacitance: its energy goes to the motor, back to the bus or into the MOSFETs, wheel turning then driven
    PlantParams p = perfect();
    p.locked = false; p.vbus = 26; p.fpwm = 16000; p.td = 0.625e-6; p.tsw = 0.2e-6; p.coss = 10e-9; p.vf = 0.8; p.rds = 0.008;
    p.R = 0.19; p.Ld = 0.36e-3; p.Lq = 0.43e-3; p.kv = 17; p.pp = 15; p.J = 5.7e-3; p.tc = 0.18; p.B = 3e-3;
    if (asym) { p.tasym = 0.3e-6; p.qboot = 0.09e-6; }
    Plant m(p);
    double w_off = 0;
    m.w = 10; m.setEnabled(true);
    for (int k = 0; k < 4400; k++) {
      if (k == 4000) { m.setEnabled(false); w_off = m.w; m.w = 60; }  // driver off, back-EMF above the bus: the diodes rectify
      const double u = k < 1000 ? 0 : 1.5, al = -u * std::sin(m.th), be = u * std::cos(m.th);
      m.setDuty(0.5 + al / p.vbus, 0.5 + (-0.5 * al + std::sqrt(3) / 2 * be) / p.vbus, 0.5 + (-0.5 * al - std::sqrt(3) / 2 * be) / p.vbus);
      m.advance(62.5e-6);
    }
    m.energy.in += p.J * (60 * 60 - w_off * w_off) / 2;  // speed given by hand
    check(asym ? "node capacitance, unequal dead times: energy balance" : "node capacitance: energy balance", 1 + m.energyMissing() / m.energy.size(), 1, 0.001);
  }
  printf("%s\n", fails ? "model check FAILED" : "model check passed");
  return fails ? 1 : 0;
}
