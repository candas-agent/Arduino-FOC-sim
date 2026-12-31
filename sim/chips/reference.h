// The textbook result of the functions that sketches/targeted_chip_numbers calls on the chip, in double precision (docs/chips.md); part of
// avr_runner.cpp and numbers.cpp, which define `out`.
// One line of the sketch: # FUNCTION <name> <inputs> <results>, each a float as 8 hexadecimal digits.
static int failed = 0;
static void check(bool ok, const std::string& name, const char* detail) {
  failed += !ok;
  fprintf(out, "CHECK %s %s | %s\n", ok ? "ok" : "FAIL", name.c_str(), detail);
}
static float real(const std::string& hex) {
  const uint32_t x = strtoul(hex.c_str(), nullptr, 16);
  float f;
  memcpy(&f, &x, 4);
  return f;
}
// worst error of each kind of value of a function: # VALUE <tolerance> <result> <expected, from the inputs> <name>
struct Worst { double err = -1, tol = 0; long n = 0; std::string at; };
static std::map<std::string, Worst> worst;
static void value(const std::string& name, double tol, double got, double want, const std::string& at) {
  Worst& w = worst[name];
  w.tol = tol;
  w.n++;
  const double e = fabs(got - want);
  if (std::isnan(w.err) || !(std::isnan(e) || e > w.err)) return;
  w.err = e;
  char s[200];
  snprintf(s, sizeof s, "%s: %.6g, %.6g expected", at.c_str(), got, want);
  w.at = s;
}
static void worstOf() {
  for (const auto& w : worst) {
    char d[300];
    snprintf(d, sizeof d, "worst error %.3g (tolerance %.3g) over %ld points, at %s", w.second.err, w.second.tol, w.second.n, w.second.at.c_str());
    check(w.second.err <= w.second.tol, w.first, d);
  }
}
static const double PI2 = 6.283185307179586, ROOT3 = 1.7320508075688772;
static std::string text(const char* format, double a, double b = 0, double c = 0, double d = 0) {
  char s[160];
  snprintf(s, sizeof s, format, a, b, c, d);
  return s;
}
static void function(std::istringstream& in) {
  std::string f, h;
  std::vector<double> x;
  in >> f;
  while (in >> h) x.push_back(real(h));
  auto kind = [](double a) { return a < 0 ? " [negative angle]" : a > PI2 ? " [several turns]" : " [usual]"; };
  if (f == "sin") value("_sin" + std::string(kind(x[0])), 5e-4, x[1], sin(x[0]), text("%.4f rad", x[0]));
  else if (f == "cos") value("_cos" + std::string(kind(x[0])), 5e-4, x[1], cos(x[0]), text("%.4f rad", x[0]));
  else if (f == "atan2") value("_atan2 [usual]", 2e-3, x[2], atan2(x[0], x[1]), text("y %g, x %g", x[0], x[1]));
  else if (f == "normalize") {
    const double e = remainder(x[1] - x[0], PI2), tol = 2e-6 + fabs(x[0]) * 1.2e-7;
    value("_normalizeAngle" + std::string(kind(x[0])), 1, fabs(e) / tol + (x[1] < 0 || x[1] > PI2 * (1 + 1e-7) ? 1e3 : 0), 0, text("%.6g rad gives %.6g, error in units of the last digit of a float", x[0], x[1]));
  } else if (f == "sqrt") value("_sqrtApprox, relative [usual]", 0.05, x[1] / sqrt(x[0]), 1, text("of %g", x[0]));
  else if (f == "park") {  // ia ib ic angle, id iq
    const double al = (2 * x[0] - x[1] - x[2]) / 3, be = (x[1] - x[2]) / ROOT3, c = cos(x[3]), s = sin(x[3]), n = hypot(al, be);
    value("currents d and q (getFOCCurrents)" + std::string(kind(x[3])), 2e-3, hypot(x[4] - (al * c + be * s), x[5] - (be * c - al * s)) / n, 0, text("ia %.3f, ib %.3f A, %.4f rad, part of the current", x[0], x[1], x[3]));
  } else if (f == "voltage") {  // sine or space vector, Uq, Ud, angle, duty cycles; supply 12 V
    const double al = x[2] * cos(x[3]) - x[1] * sin(x[3]), be = x[2] * sin(x[3]) + x[1] * cos(x[3]);
    value((x[0] ? "SpaceVectorPWM: voltage vector" : "SinePWM: voltage vector") + std::string(kind(x[3])), 0.02,
          hypot(12 * (2 * x[4] - x[5] - x[6]) / 3 - al, 12 * (x[5] - x[6]) / ROOT3 - be), 0, text("Uq %.2f, Ud %.2f V, %.4f rad, error [V]", x[1], x[2], x[3]));
  } else if (f == "encoder") {  // counts per turn, counts, angle within the turn, turns, getSensorAngle()
    const double a = x[1] / x[0] * PI2;
    char name[80];
    snprintf(name, sizeof name, "Encoder of %.0f pulses per turn: angle [%s]", x[0] / 4, x[1] < 0 ? "negative" : "usual");
    value(name, 1e-3, x[2] + x[3] * PI2, a, text("%.0f counts", x[1]));
    snprintf(name, sizeof name, "Encoder of %.0f pulses per turn: getSensorAngle() [%s]", x[0] / 4, x[1] < 0 ? "negative" : "usual");
    value(name, 1e-3, x[4], a, text("%.0f counts", x[1]));
  } else if (f == "bits") {  // resolution of a magnetic sensor, its counts per turn as the library has it, through its angle for a quarter of a turn
    char name[80];
    snprintf(name, sizeof name, "Magnetic sensor of %.0f bits: angle [usual]", x[0]);
    value(name, 1e-3, x[1], PI2 / 4, "a quarter of a turn");
  } else if (f == "back") check(x[0] == 0, "_micros() never goes back", text("%.0f times in 50 ms", x[0]).c_str());
  else if (f == "loops") fprintf(out, "%.0f loops in 0.5 s: %.0f us each\n", x[0], 5e5 / x[0]);
  else check(false, "function " + f, "not in sim/chips/reference.h");
}
