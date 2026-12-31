// Targeted test of the serial port of an STM32 (suite/targeted.py, docs/targeted.md). Commander, monitor(), the HardwareSerial of the STM32
// Arduino core and the drivers of ST run as they are on the simulated USART2 of sim/stm32/board: each byte takes its time on the wire,
// and the core keeps 63 of them at most.
//   use: 0 sending, 1 receiving, 2 100 commands per second, 3 commands without pause and without answers, 4 the same with the answers of
//        the default setting, 5 the same with \n instead of \r\n, 6 monitor() every 10 loops
// The motor is a stand-in: one loop of its control lasts LOOP. Every check runs:  CHECK <ok|FAIL> <name> [<board>] | <detail>
#include <SimpleFOC.h>
#include "../targeted_stm32_sensors/signals.h"

static const double LOOP = 205e-6;  // loopFOC() + move() on a GD32F103 at 64 MHz, measured
static const double BYTE = 10 / 115200.0;
#ifdef STM32G4xx
SimSerial Port(PB4, PB3);  // PA2 is on the low-power serial port first
#elif defined(STM32G0xx)
SimSerial Port(PA15, PA14);  // the same
#else
SimSerial Port(PA3, PA2);
#endif
static std::string g_out;
static double g_last_out = 0, g_shortest = 1;
static void out(uint8_t c, double t) {
  g_out += (char)c;
  g_shortest = std::min(g_shortest, t - g_last_out);
  g_last_out = t;
}
// the other end sends this text again and again, without a pause (or one every `period` seconds), until `until`; returns the bytes sent
static long feed(const char* text, double until, double period = 0) {
  long n = 0;
  for (double t = simMcuTime() + 1e-5; t < until;) {
    const double start = t;
    for (const char* c = text; *c; c++) { t += BYTE; simUartIn(*c, t); n++; }
    if (period) t = start + period;
  }
  return n;
}

// ---------------------------------------------------------------- sending
static int g_place = 0;  // of the next byte in the circular buffer of 64 bytes: the core sends in one block up to its end only
static const std::string TEXT = "abcdefghijklmnopqrstuvwxyz0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZ+-", FILL = TEXT + TEXT + TEXT;
static void put(int from, int n) { Port.write((const uint8_t*)FILL.data() + from, n); g_place = (g_place + n) % 64; }
static void sent() { Port.flush(); delay(2); }
static double timeToWrite(int n, int before, int place) {
  sent();
  if (g_place != place) put(0, (place - g_place + 64) % 64);
  sent();
  g_out.clear();
  if (before) put(0, before);
  const double t = simMcuTime();
  put(before, n);
  const double took = simMcuTime() - t;
  sent();
  if (g_out != FILL.substr(0, before + n)) check(false, "bytes sent", "%d bytes written, %d on the wire or not the same", before + n, (int)g_out.size());
  return took;
}
static void sending() {
  // means measured on a GD32F103 (foc-testbench, 2026-12-29), at places in the buffer that are not known
  const struct { int n, before; double ms; } c[] = {{20, 0, 0}, {63, 0, 0}, {64, 0, 5.0}, {100, 0, 5.6}, {190, 0, 15.4}, {1, 63, 5.4}};
  g_shortest = 1;
  for (const auto& x : c) {
    double lo = 1, hi = 0;
    for (int place = 0; place < 64; place += 7) {
      const double took = timeToWrite(x.n, x.before, place);
      lo = std::min(lo, took); hi = std::max(hi, took);
    }
    char name[60];
    snprintf(name, sizeof name, x.before ? "time to write %d byte after %d" : "time to write %d bytes", x.n, x.before);
    check(x.ms > lo * 1e3 - 0.1 && x.ms < hi * 1e3 + 0.1, name, "%.2f to %.2f ms, %.1f measured on a GD32F103", lo * 1e3, hi * 1e3, x.ms);
  }
  check(fabs(simUartBaud() / 115200 - 1) < 0.02, "speed", "%.0f bauds for 115200 asked, bytes %.1f us apart", simUartBaud(), g_shortest * 1e6);
  g_out.clear();
  Port.print(12.3456, 4); Port.println(); Port.flush(); delay(2);
  check(g_out == "12.3456\r\n", "bytes sent", "a number with four decimals and an end of line: %d bytes", (int)g_out.size());
}
static void receiving() {
  std::string got;
  const char* text = "T0.800\r\nT0.750\r\n";
  long sent = feed(text, simMcuTime() + 0.1);
  while (simMcuTime() < 0.2) while (Port.available()) got += (char)Port.read();
  bool same = (long)got.size() == sent;
  for (size_t i = 0; i < got.size(); i++) same &= got[i] == text[i % 16];
  check(same, "bytes received", "%d of %ld without pause", (int)got.size(), sent);
  got.clear();
  sent = feed(text, simMcuTime() + 0.02);
  delay(30);
  while (Port.available()) got += (char)Port.read();
  check(got.size() == 63, "bytes received", "noted: the program does not read for 30 ms: %d of %ld kept", (int)got.size(), sent);
}

// ---------------------------------------------------------------- the loop of a motor with Commander or monitor()
Commander command(Port);
BLDCMotor motor(7);
static long g_done = 0;
static void onTarget(char* cmd) { command.scalar(&motor.target, cmd); g_done++; }
static void loops(const char* name, double seconds, double limit, long commands, bool noted = false, bool slow = false) {
  double worst = 0;
  long n = 0;
  const double end = simMcuTime() + seconds;
  while (simMcuTime() < end) {
    const double t = simMcuTime();
    delayMicroseconds((unsigned)(LOOP * 1e6));
    motor.monitor();
    command.run();
    worst = std::max(worst, simMcuTime() - t);
    n++;
  }
  check(noted || worst < limit, "longest loop", "%s%.2f ms for a loop of %.2f ms, %ld loops: %s", noted ? "noted: " : "", worst * 1e3, LOOP * 1e3, n, name);
  // answers longer than the commands cannot all be sent in the same time: some commands are lost whatever the program does
  if (commands) check(slow || (g_done >= commands - 1 && g_done <= commands), "commands", "%s%ld of %ld carried out", slow ? "noted: " : "", g_done, commands);
}

void setup() {
  sim_on_error = onError;
  sim_uart_out = out;
  Port.begin(115200);
  const int use = (int)sim_cfg("use", 0);
  const double now = simMcuTime();
  command.add('T', onTarget, "target");
  if (use == 0) sending();
  if (use == 1) receiving();
  if (use == 2) { const long n = feed("T0.800\r\n", now + 0.5, 0.01) / 8; loops("100 commands per second, with the answers", 0.6, 1e-3, n); }
  if (use >= 3 && use <= 5) {
    if (use == 3) command.verbose = VerboseMode::nothing;
    const char* text = use == 5 ? "T1\nT2\n" : "T0.800\r\nT0.750\r\n";
    const long n = feed(text, now + 0.5) / (strlen(text) / 2);
    loops(use == 3 ? "commands without pause for 0.5 s, no answers" : use == 4 ? "commands without pause for 0.5 s, with the answers" : "short commands without pause for 0.5 s, lines that end with \\n alone, with the answers", 0.8, 20e-3, n, false, use != 3);
  }
  if (use == 6) {
    motor.useMonitoring(Port);
    motor.monitor_variables = _MON_TARGET | _MON_VOLT_Q | _MON_VOLT_D | _MON_CURR_Q | _MON_CURR_D | _MON_VEL | _MON_ANGLE;
    motor.monitor_downsample = 10;
    loops("monitor() with 7 values every 10 loops", 0.3, 0, 0, true);
    Port.flush(); delay(2);
    const size_t lines = std::count(g_out.begin(), g_out.end(), '\n');
    check(lines > 10 && g_out.size() / lines > 20, "bytes sent", "%d lines of %d bytes", (int)lines, lines ? (int)(g_out.size() / lines) : 0);
  }
  Serial.println("DONE");
  sim_end();
}
void loop() {}
