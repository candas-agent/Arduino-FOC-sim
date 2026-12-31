// Runs the program of an Arduino Uno (ATmega328P) or Mega (ATmega2560), the bytes that would be flashed, in the emulator simavr,
// wired to the simulated motor (sim/model/plant.h). docs/chips.md.
//   runner <program.elf> <scenario.cfg> <output directory>      writes serial.log and info.txt there, as the other test programs
// The timers are the ones of this file: simavr has no phase-correct PWM, the mode of every PWM output of an Arduino.
// The sketch gets the number of the case in GPIOR0 and writes text in GPIOR2 (sim_put in chip_link.h): no flash, no time for a serial
// port. Its lines that start with # ask this program for a check (see line()); the others go to serial.log.
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <map>
#include <sstream>
#include <string>
extern "C" {
#include <simavr/avr_adc.h>
#include <simavr/avr_ioport.h>
#include <simavr/avr_spi.h>
#include <simavr/avr_timer.h>
#include <simavr/avr_uart.h>
#include <simavr/sim_avr.h>
#include <simavr/sim_elf.h>
}
#include "../model/plant.h"


static avr_t* mcu;
static FILE* out;
static std::map<std::string, double> cfg;
static double cfgv(const char* k, double d) { return cfg.count(k) ? cfg[k] : d; }
static double now() { return mcu->cycle / 16e6; }

// ---- timers: normal, fast PWM and phase-correct PWM, 8 bits; what the core of Arduino and the library use ----
struct Timer {
  char name;
  bool wide;                           // 16 bit registers
  uint16_t tccra, tccrb, tcnt, ocr[3];
  avr_int_vector_t* overflow = nullptr;
  uint64_t start = 0;                  // cycle of a passage at 0
  bool stopped = false;
  int prescaler() const {
    static const int usual[8] = {0, 1, 8, 64, 256, 1024, 0, 0}, second[8] = {0, 1, 8, 32, 64, 128, 256, 1024};
    return (name == '2' ? second : usual)[mcu->data[tccrb] & 7];
  }
  bool centred() const { return (mcu->data[tccra] & 3) == 1; }  // phase-correct: up, then down. The other mode met here: fast PWM
  bool known() const {
    const int a = mcu->data[tccra] & 3, b = mcu->data[tccrb] & (wide ? 0x18 : 0x08);
    return !b && (a == 1 || (a == 3 && !wide));
  }
  uint64_t period() const { return (centred() ? 510 : 256) * (uint64_t)prescaler(); }
  int count() const {
    if (stopped || !prescaler()) return 0;
    const int n = (mcu->cycle - start) / prescaler() % (centred() ? 510 : 256);
    return n > 255 ? 510 - n : n;
  }
};
static std::map<char, Timer> timers;
static bool frozen = false;            // GTCCR: every timer stopped

static avr_cycle_count_t overflowed(avr_t*, avr_cycle_count_t when, void* p) {
  Timer& t = *(Timer*)p;
  t.start = when;
  avr_raise_interrupt(mcu, t.overflow);
  return when + t.period();
}
static void restart(Timer& t, int count) {
  avr_cycle_timer_cancel(mcu, overflowed, &t);
  if (frozen || !t.prescaler()) { t.stopped = true; return; }
  t.stopped = false;
  t.start = mcu->cycle - (uint64_t)count * t.prescaler();
  if (t.overflow) avr_cycle_timer_register(mcu, t.start + t.period() - mcu->cycle, overflowed, &t);
}
static void writeControl(avr_t*, avr_io_addr_t a, uint8_t v, void* p) {
  Timer& t = *(Timer*)p;
  const int count = t.count(), before = mcu->data[t.tccrb] & 7, mode = mcu->data[t.tccra] & 3;
  mcu->data[a] = v;
  if ((mcu->data[t.tccrb] & 7) != before || (mcu->data[t.tccra] & 3) != mode) restart(t, count);
}
static void writePlain(avr_t*, avr_io_addr_t a, uint8_t v, void*) { mcu->data[a] = v; }
static void writeCount(avr_t*, avr_io_addr_t a, uint8_t v, void* p) {
  Timer& t = *(Timer*)p;
  if (a == t.tcnt) restart(t, v);
}
static uint8_t readCount(avr_t*, avr_io_addr_t a, void* p) {
  Timer& t = *(Timer*)p;
  return a == t.tcnt ? t.count() : 0;  // 8 bit modes: high byte 0
}
static void writeGtccr(avr_t*, avr_io_addr_t a, uint8_t v, void*) {
  const bool was = frozen;
  frozen = v & 0x80;
  mcu->data[a] = v;
  if (frozen != was) for (auto& t : timers) restart(t.second, t.second.count());
}
static void hook(uint16_t a, avr_io_write_t w, avr_io_read_t r, void* p) {
  auto& io = mcu->io[AVR_DATA_TO_IO(a)];
  io.w.c = w;
  io.w.param = p;
  if (r) { io.r.c = r; io.r.param = p; }
}
static void addTimer(char name, bool wide, uint16_t tccra, uint16_t tcnt, uint16_t a, uint16_t b, uint16_t c = 0) {
  Timer& t = timers[name];
  t = {name, wide, tccra, (uint16_t)(tccra + 1), tcnt, {a, b, c}};
  for (avr_io_t* io = mcu->io_port; io; io = io->next)
    if (!strcmp(io->kind, "timer") && ((avr_timer_t*)io)->name == name) t.overflow = &((avr_timer_t*)io)->overflow;
  hook(tccra, writeControl, nullptr, &t);
  hook(tccra + 1, writeControl, nullptr, &t);
  hook(tcnt, writeCount, readCount, &t);
  if (wide) hook(tcnt + 1, writePlain, readCount, &t);
  for (uint16_t o : t.ocr) if (o) { hook(o, writePlain, nullptr, &t); if (wide) hook(o + 1, writePlain, nullptr, &t); }
}

// ---- pins of the board: port, bit and, for a PWM output, timer and channel ----
struct Pin { char port; int bit; char timer; int channel; };
static bool mega;
static Pin pin(int n) {
  static const std::map<int, Pin> uno = {{2, {'D', 2}}, {3, {'D', 3, '2', 1}}, {5, {'D', 5, '0', 1}}, {6, {'D', 6, '0', 0}}, {8, {'B', 0}},
    {9, {'B', 1, '1', 0}}, {10, {'B', 2, '1', 1}}, {11, {'B', 3, '2', 0}}};
  static const std::map<int, Pin> big = {{2, {'E', 4, '3', 1}}, {3, {'E', 5, '3', 2}}, {4, {'G', 5, '0', 1}}, {5, {'E', 3, '3', 0}}, {6, {'H', 3, '4', 0}}, {8, {'H', 5, '4', 2}},
    {9, {'H', 6, '2', 1}}, {10, {'B', 4, '2', 0}}, {11, {'B', 5, '1', 0}}, {13, {'B', 7, '0', 0}}, {18, {'D', 3}}, {19, {'D', 2}}, {20, {'D', 1}}, {21, {'D', 0}}};
  const auto& m = mega ? big : uno;
  if (!m.count(n)) { fprintf(stderr, "pin %d is not in sim/chips/avr_runner.cpp\n", n); exit(3); }
  return m.at(n);
}
static bool portBit(const Pin& p) {
  avr_ioport_state_t s;
  avr_ioctl(mcu, AVR_IOCTL_IOPORT_GETSTATE(p.port), &s);
  return s.ddr >> p.bit & s.port >> p.bit & 1;
}
static void drive(int n, bool level) {
  const Pin p = pin(n);
  avr_raise_irq(avr_io_getirq(mcu, AVR_IOCTL_IOPORT_GETIRQ(p.port), p.bit), level);
}
static double duty(int n) {
  const Pin p = pin(n);
  const Timer& t = timers[p.timer];
  if (!(mcu->data[t.tccra] >> (6 - 2 * p.channel) & 2)) return portBit(p);  // analogWrite() of 0 and 255: a plain output
  const int c = mcu->data[t.ocr[p.channel]] + (t.wide ? mcu->data[t.ocr[p.channel] + 1] << 8 : 0);
  return std::min(1.0, t.centred() ? c / 255.0 : (c + 1) / 256.0);
}

// ---- the motor ----
static Plant* plant;
static int pwm[3], enable_pin = 8, encoder[2] = {-1, -1}, hall[3] = {-1, -1, -1}, sense[2] = {-1, -1};
static double sense_gain = 0.5;
struct Sums { double t0, th0, iq0, speed2 = 0, back = 0; long n = 0; uint64_t c0; } sums;
static void readHalls() { for (int k = 0; k < 3; k++) if (hall[k] >= 0) drive(hall[k], plant->hallCode() >> (2 - k) & 1); }
static avr_cycle_count_t motorTick(avr_t*, avr_cycle_count_t when, void*) {
  static int part = 0;
  if (part++ % 10 == 0) {  // 10 steps of 51 cycles for one PWM period
    plant->setDuty(duty(pwm[0]), duty(pwm[1]), duty(pwm[2]));
    plant->setEnabled(portBit(pin(enable_pin)));
  }
  plant->advance(51 / 16e6);
  double i[3];
  plant->phaseCurrents(i[0], i[1], i[2]);
  for (int k = 0; k < 2; k++)
    if (sense[k] >= 0) avr_raise_irq(avr_io_getirq(mcu, AVR_IOCTL_ADC_GETIRQ, ADC_IRQ_ADC0 + sense[k]), std::max(0.0, std::min(5000.0, 2500 + 1000 * sense_gain * i[k])));
  return when + 51;
}
static void window() { sums = {}; sums.t0 = now(); sums.c0 = mcu->cycle; if (plant) { sums.th0 = plant->mechAngle(); sums.iq0 = plant->iq_acc; } }

// ---- output of the sketch ----
static bool done = false;
#include "reference.h"
static void line(const std::string& s) {
  char d[200];
  if (s[0] != '#') { fprintf(out, "%s\n", s.c_str()); if (s == "DONE") done = true; return; }
  std::istringstream in(s.substr(1));
  std::string what, a, b, name;
  in >> what;
  if (what == "FUNCTION") { function(in); return; }
  if (what == "WINDOW") { window(); return; }
  in >> a >> b;
  std::getline(in >> std::ws, name);
  const double want = atof(a.c_str()), tol = atof(b.c_str()), dt = now() - sums.t0;
  double got = 0;
  const char* unit = "";
  if (what == "TIME") { got = dt * 1e3; unit = "ms"; }
  else if (!plant) { check(false, name, "no motor in this case"); return; }
  else if (what == "SPEED") { got = (plant->mechAngle() - sums.th0) / dt; unit = "rad/s"; }
  else if (what == "TURN") { got = plant->mechAngle() - sums.th0; unit = "rad"; }
  else if (what == "ANGLE") { got = plant->mechAngle(); unit = "rad"; }
  else if (what == "CURRENT") { got = (plant->iq_acc - sums.iq0) / dt; unit = "A, real"; }
  else { fprintf(out, "%s\n", s.c_str()); return; }
  snprintf(d, sizeof d, "%.4g %s, %.4g +- %.3g expected", got, unit, want, tol);
  check(fabs(got - want) <= tol, name, d);
}
static void put(std::string& buffer, char c) {
  if (c == '\n') { line(buffer); buffer.clear(); }
  else if (c != '\r') buffer += c;
}
static void writeText(avr_t*, avr_io_addr_t, uint8_t v, void*) { static std::string b; put(b, v); }
static void serialByte(avr_irq_t*, uint32_t v, void*) { static std::string b; put(b, v); }
// magnetic sensor on the SPI bus: every byte pair is the frame whose high byte the sketch wrote in GPIOR1
static void spiByte(avr_irq_t*, uint32_t, void*) {
  static int n = 0;
  avr_raise_irq(avr_io_getirq(mcu, AVR_IOCTL_SPI_GETIRQ(0), SPI_IRQ_INPUT), n++ % 2 ? 0 : mcu->data[0x4A]);
}
static void quiet(avr_t*, const int level, const char* format, va_list ap) { if (level <= LOG_ERROR) vfprintf(stderr, format, ap); }

int main(int argc, char** argv) {
  if (argc < 4) return 2;
  char key[80];
  double v;
  FILE* f = fopen(argv[2], "r");
  for (char ln[200]; f && fgets(ln, sizeof ln, f);) if (ln[0] != '#' && sscanf(ln, "%79[^=]=%lf", key, &v) == 2) cfg[key] = v;
  if (f) fclose(f);
  out = fopen((std::string(argv[3]) + "/serial.log").c_str(), "w");
  mega = cfgv("mega", 0);
  avr_global_logger_set(quiet);
  elf_firmware_t fw = {};
  if (elf_read_firmware(argv[1], &fw)) return 2;
  mcu = avr_make_mcu_by_name(mega ? "atmega2560" : "atmega328p");
  avr_init(mcu);
  fw.frequency = 16000000;
  avr_load_firmware(mcu, &fw);
  mcu->vcc = mcu->avcc = mcu->aref = 5000;
  addTimer('0', false, 0x44, 0x46, 0x47, 0x48);
  addTimer('1', true, 0x80, 0x84, 0x88, 0x8A, mega ? 0x8C : 0);
  addTimer('2', false, 0xB0, 0xB2, 0xB3, 0xB4);
  if (mega) {
    addTimer('3', true, 0x90, 0x94, 0x98, 0x9A, 0x9C);
    addTimer('4', true, 0xA0, 0xA4, 0xA8, 0xAA, 0xAC);
    addTimer('5', true, 0x120, 0x124, 0x128, 0x12A, 0x12C);
  }
  hook(0x43, writeGtccr, nullptr, nullptr);
  hook(0x4B, writeText, nullptr, nullptr);        // GPIOR2
  uint32_t flags = 0;                             // no copy of the serial port on the terminal
  avr_ioctl(mcu, AVR_IOCTL_UART_SET_FLAGS('0'), &flags);
  avr_irq_register_notify(avr_io_getirq(mcu, AVR_IOCTL_UART_GETIRQ('0'), UART_IRQ_OUTPUT), serialByte, nullptr);
  avr_irq_register_notify(avr_io_getirq(mcu, AVR_IOCTL_SPI_GETIRQ(0), SPI_IRQ_OUTPUT), spiByte, nullptr);
  mcu->data[0x3E] = cfgv("use", 0);               // GPIOR0
  if (cfgv("pwm_a", 0)) {
    static PlantParams p;
    p.fpwm = 16e6 / 510;
    p.R = cfgv("R", 5); p.Ld = p.Lq = cfgv("L", 1e-3); p.kv = cfgv("kv", 100); p.pp = cfgv("pp", 7);
    p.J = cfgv("J", 5e-5); p.B = cfgv("B", 1e-5); p.tc = cfgv("tc", 1e-3); p.vbus = cfgv("vbus", 12);
    p.td = p.tsw = 0; p.noise = 0; p.hdiv = 24;
    p.ppr = cfgv("ppr", 500);
    static Plant model(p);
    plant = &model;
    pwm[0] = cfgv("pwm_a", 9); pwm[1] = cfgv("pwm_b", 10); pwm[2] = cfgv("pwm_c", 11);
    encoder[0] = cfgv("enc_a", -1); encoder[1] = cfgv("enc_b", -1);
    hall[0] = cfgv("hall_a", -1); hall[1] = cfgv("hall_b", -1); hall[2] = cfgv("hall_c", -1);
    if (cfgv("inline", 0)) { sense[0] = 0; sense[1] = 1; }
    plant->onEnc = [](int k) { if (encoder[k] >= 0) drive(encoder[k], k ? plant->encB() : plant->encA()); };
    plant->onHall = [](int) { readHalls(); };
    readHalls();
    avr_cycle_timer_register(mcu, 51, motorTick, nullptr);
  }
  window();
  const double end = cfgv("setup_max", 60);
  int state = cpu_Running;
  while (!done && now() < end && state != cpu_Done && state != cpu_Crashed) state = avr_run(mcu);
  worstOf();
  if (state == cpu_Crashed) check(false, "runs to its end", "the processor crashed");
  else if (!done) check(false, "runs to its end", "the sketch did not end within the time given");
  for (const auto& t : timers) if (!t.second.known()) fprintf(out, "timer %c in a mode that the simulation does not have\n", t.first);
  fclose(out);
  f = fopen((std::string(argv[3]) + "/info.txt").c_str(), "w");
  fprintf(f, "t_end=%.6f\n", now());
  fclose(f);
  return 0;
}
