// Raw values of the simulated pins and buses, without any class of the library: pins.py decodes them with the formulas
// of the data sheets and compares them with the true state of the motor. One group (sim_cfg "group") per run, one line of
// numbers per reading.
#include <SPI.h>
#include <SimpleFOC.h>
#include <Wire.h>
#include "sim_truth.h"

static void row(std::initializer_list<double> x) {
  char s[40];
  for (double v : x) { snprintf(s, sizeof s, "%.9g ", v); Serial.print(s); }
  Serial.println("ROW");
}

static int spiRead() { SPI.transfer16(0xFFFF); return SPI.transfer16(0x0000); }  // read ANGLECOM, the answer comes one frame later
static int i2cRead(int address, int reg, double* us) {  // two registers, high byte first
  const unsigned long t0 = micros();
  Wire.beginTransmission(address);
  Wire.write((uint8_t)reg);
  Wire.endTransmission(false);
  Wire.requestFrom(address, 2);
  const int hi = Wire.read(), lo = Wire.read();
  *us = micros() - t0;
  return hi << 8 | lo;
}

// a magnet at known angles, still
static void magnet() {
  static const int at[4][2] = {{0, 0}, {0x36, 0x0C}, {0x40, 0xFE}, {0x06, 0x03}};
  const int chip = (int)sim_cfg("i2c_chip", 0);
  Wire.begin();
  Wire.setClock(400000);
  for (int k = 0; k < 500; k++) {
    const double turns = -2.3 + 0.0103717 * k;
    sim_magnet(turns, 0);
    double us = 0;
    const int spi = spiRead(), i2c = i2cRead(at[chip][0], at[chip][1], &us), an = analogRead(A3);
    pulseIn(30, HIGH, 100000);  // a pulse can have started before the magnet moved
    row({turns, (double)spi, (double)i2c, us, (double)an, (double)pulseIn(30, HIGH, 100000)});
  }
}

// a motor that turns: encoder counted from its interrupts, index, hall and SPI levels
static volatile long count = 0, wrong = 0;
static volatile int last = 0;
static double rise = -1e9, fall = -1e9;
static double mech() { return sim_truth().angle_el / sim_cfg("pp", 11); }
static void ab() {  // forward: B before A, 00 01 11 10 (which one leads is a choice of wiring)
  static const int next[4] = {1, 3, 0, 2};
  const int s = digitalRead(2) << 1 | digitalRead(3);
  if (s == next[last]) count++;
  else if (last == next[s]) count--;
  else wrong++;
  last = s;
}
static void index() { (digitalRead(4) ? rise : fall) = mech(); }
static void turning() {
  last = digitalRead(2) << 1 | digitalRead(3);
  attachInterrupt(digitalPinToInterrupt(2), ab, CHANGE);
  attachInterrupt(digitalPinToInterrupt(3), ab, CHANGE);
  attachInterrupt(digitalPinToInterrupt(4), index, CHANGE);
  auto print = [] { row({mech(), (double)count, (double)wrong, rise, fall, (double)spiRead(), (double)(digitalRead(5) << 2 | digitalRead(6) << 1 | digitalRead(7))}); };
  print();
  void* p = _configure3PWM(25000, 9, 5, 6);
  double e = sim_truth().angle_el;
  for (int k = 0; k < 9000; k++) {  // a field that turns 1.6 turns forward, then 2.6 back
    e += k < 3200 ? 0.022 : -0.0197;
    const double al = cos(e), be = sin(e), u = 0.4;
    _writeDutyCycle3PWM(0.5 + u * al, 0.5 + u * (-0.5 * al + 0.8660254 * be), 0.5 + u * (-0.5 * al - 0.8660254 * be), p);
    delayMicroseconds(200);
    if (k % 20 == 0) print();
  }
}

// currents through a motor held still, read by the ADC
static void currents() {
  sim_load(1000);
  void* p = _configure3PWM(25000, 9, 5, 6);
  static const double u[][2] = {{0, 0}, {0.1, 0}, {-0.05, 0.12}, {-0.12, -0.03}, {0.02, -0.15}, {0.45, 0.1}, {-0.45, -0.1}};
  for (auto& x : u) {
    _writeDutyCycle3PWM(0.5 + x[0], 0.5 - 0.5 * x[0] + 0.8660254 * x[1], 0.5 - 0.5 * x[0] - 0.8660254 * x[1], p);
    delay(50);
    for (int k = 0; k < 2000; k++) {
      delayMicroseconds(40);
      const SimTruth t = sim_truth();
      row({t.ia, t.ib, t.ic, (double)analogRead(A0), (double)analogRead(A1), (double)analogRead(A2)});
    }
  }
}

void setup() {
  Serial.begin(115200);
  const int g = (int)sim_cfg("group", 0);
  if (g == 0) magnet();
  if (g == 1) turning();
  if (g == 2) currents();
  sim_end();
}
void loop() {}
