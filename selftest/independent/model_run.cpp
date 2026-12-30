// Runs the motor model (sim/model/plant.cpp, stepper.cpp) on one case and prints a line per PWM period: check.py plays the
// same duty cycles in independent models. Arguments: key=value.
#include "plant.h"
#include "stepper.h"
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <map>
#include <string>

static std::map<std::string, double> cfg;
static double C(const char* k, double d) { return cfg.count(k) ? cfg[k] : d; }

static void stepper() {  // constant coil duties, then the bridges off
  StepperParams p;
  p.vbus = C("vbus", 24); p.fpwm = C("fpwm", 25000); p.vf = C("vf", 0.8); p.pp = 50; p.R = C("R", 1.5); p.L = C("L", 2.8e-3);
  p.kt = C("kt", 0.17); p.det = C("det", 0.01); p.J = C("J", 1e-4); p.B = C("B", 1e-3); p.tc = 0; p.th0 = C("th0", 0); p.hybrid = C("hybrid", 0) != 0; p.hdiv = C("hdiv", 16);
  StepperPlant m(p);
  m.w = C("w0", 0);
  const int n = (int)C("n", 1000), off = (int)C("off", 1 << 30);
  for (int k = 0; k <= n; k++) {
    double a, b;
    m.coilCurrents(a, b);
    printf("%.9g %.9g %.9g %.9g %.9g %.9g %.9g\n", m.time(), a, b, m.w, m.elAngle(), m.energy.missing(), m.energy.size());
    m.setCoils(C("ua", 0), C("ub", 0));
    m.setCoilEnable(k < off ? 3 : 0);
    m.advance((k + 1) / p.fpwm - m.time());
  }
}

static void leg() {  // the losses of one leg with a constant current, per PWM period
  HeatParams p;
  p.rds_tc = 0;
  Heat m(p);
  const double ts = 1 / C("fpwm", 16000), td = C("td", 0), d = 0.5, i[3] = {C("i", 0), 0, 0};
  const int off[3] = {2, 2, 2}, high[3] = {1, 2, 2}, low[3] = {0, 2, 2};
  double before[2] = {0, 0};
  for (int k = 0; k < 2; k++) {
    before[0] = m.e[0]; before[1] = m.e[1];
    const struct { double time; const int* st; } part[] = {{(1 - d) / 2 * ts, low}, {td, off}, {d * ts - td, high}, {td, off}, {(1 - d) / 2 * ts - td, low}};
    for (const auto& x : part) m.step(x.time, i, x.st, C("vbus", 26), C("rds", 0.005), 0.8, p);
  }
  printf("%.9g %.9g\n", m.e[0] - before[0], m.e[1] - before[1]);
}

int main(int n, char** a) {
  for (int k = 1; k < n; k++) {
    const char* e = strchr(a[k], '=');
    cfg[std::string(a[k], e - a[k])] = atof(e + 1);
  }
  if (C("stepper", 0)) { stepper(); return 0; }
  if (C("leg", 0)) { leg(); return 0; }
  PlantParams p;
  p.vbus = C("vbus", 26); p.cbus = C("cbus", 0); p.rsup = C("rsup", 0.1); p.esr = C("esr", 0); p.vbr = C("vbr", 0); p.isink = C("isink", 1e9); p.supply_open = C("supply_open", 0);
  p.rbrake = C("rbrake", 0); p.vbrake = C("vbrake", 0); p.vbrake_hyst = C("vbrake_hyst", 0);
  p.td = C("td", 0); p.tsw = 0; p.coss = 0; p.noise = 0; p.vf = C("vf", 0.8); p.rds = C("rds", 0.005); p.fpwm = C("fpwm", 16000);
  p.R = C("R", 0.155); p.Ld = C("Ld", C("L", 0.4e-3)); p.Lq = C("Lq", C("L", 0.4e-3)); p.lsat = C("lsat", 0); p.isat = C("isat", 10);
  p.ed = C("ed", 0); p.eq = C("eq", 0); p.fe = C("fe", 3000); p.feq = C("feq", 0); p.ed2 = C("ed2", 0); p.eq2 = C("eq2", 0); p.fe2 = C("fe2", 15000); p.feq2 = C("feq2", 0); p.kv = C("kv", 17.17); p.pp = (int)C("pp", 15); p.J = C("J", 1e4);
  p.tc = C("tc", 0); p.ts = C("ts", 0); p.vs = C("vs", 0.05); p.cog = C("cog", 0); p.ncog = C("ncog", 90); p.cogph = C("cogph", 0); p.B = C("B", 0); p.h5 = C("h5", 0); p.h7 = C("h7", 0); p.dta = C("dta", 0); p.dsb = C("dsb", 0); p.th0 = 0;
  p.hoff = C("hoff", 0); p.hea = C("hea", 0); p.heb = C("heb", 0); p.hec = C("hec", 0); p.hda = C("hda", 0); p.hdb = C("hdb", 0);
  p.hdc = C("hdc", 0); p.hhyst = C("hhyst", 0); p.hjit = C("hjit", 0);
  p.heat.on = true; p.heat.rds_tc = p.heat.ton = p.heat.toff = p.heat.qrr = 0;  // conduction only: what the circuit has
  p.heat.cj = C("cj", 1e-3); p.heat.cc = C("cc", 5e-3); p.heat.cs = C("cs", 0.05);
  p.adc_shunt = p.adc3 = C("shunts", 0) != 0;
  p.adc_tsamp = C("tsamp", 0); p.adc_tconv = C("tconv", 0); p.tset = C("settle", 0);
  p.bms.idis = C("idis", 0); p.bms.tdis = C("tdis", 0); p.bms.idis2 = C("idis2", 0); p.bms.tdis2 = C("tdis2", 0);
  p.bms.ichg = C("ichg", 0); p.bms.tchg = C("tchg", 0);
  Plant m(p);
  m.w = C("w0", 0);
  const int periods = (int)C("n", 200), off = (int)C("off", 1 << 30);
  const double ts = 1 / p.fpwm;
  const int more = (int)C("more", 0), less = (int)C("less", 0);  // uq for `more` periods, then uq_less for `less`, and again
  double lowest = p.vbus;  // bus voltage, in the period before
  for (int k = 0; k <= periods; k++) {
    const double uq = less > 0 && k % (more + less) >= more ? C("uq_less", 0) : C("uq", 1);
    const double al = -uq * std::sin(m.th), be = uq * std::cos(m.th);
    const double v[3] = {al, -0.5 * al + std::sqrt(3) / 2 * be, -0.5 * al - std::sqrt(3) / 2 * be};
    double d[3], i[3];
    int en = k < off ? 7 : 0;
    for (int x = 0; x < 3; x++) d[x] = 0.5 + v[x] / p.vbus;
    if (en && C("six_steps", 0)) {  // the phase with the smallest voltage is left open
      int f = 0;
      for (int x = 1; x < 3; x++) if (std::fabs(v[x]) < std::fabs(v[f])) f = x;
      for (int x = 0; x < 3; x++) d[x] = 0.5 + (x == f ? 0 : v[x] > 0 ? uq : -uq) / p.vbus;
      en &= ~(1 << f);
    }
    m.phaseCurrents(i[0], i[1], i[2]);
    printf("%.9g %.9g %.9g %.9g %.9g %.9g %.9g %.9g %.9g %.9g %.9g %d %d", m.time(), i[0], i[1], i[2], m.w, m.th, m.te, m.vb, d[0], d[1],
           d[2], en, m.hallCode());
    for (double e : m.heat.e) printf(" %.9g", e);
    printf(" %.9g %.9g %.9g %.9g %.9g %.9g %d %.9g %.9g %.9g\n", m.heat.tj[0], m.heat.ts, m.adc_last[0], m.adc_last[1], m.adc_last[2],
           m.isup_acc, m.bms.trip, lowest, m.energyMissing(), std::fabs(m.energy.in) + m.energy.out);
    m.setDuty(d[0], d[1], d[2]);
    m.setPhaseEnable(en);
    lowest = m.vb;
    for (int j = 1, parts = p.esr > 0 ? 100 : 1; j <= parts; j++) {
      m.advance(ts * (k + j / (double)parts) - m.time());
      lowest = std::min(lowest, m.vb);
    }
  }
  for (const Plant::Edge& e : m.edges) fprintf(stderr, "%.9g %d\n", e.t, e.code);
}
