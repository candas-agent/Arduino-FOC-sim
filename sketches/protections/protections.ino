// Protections of the library (overcurrent_limit, overvoltage_limit, sensor_protection) on the hub motor of edge_hub_hall.
// O<A> / V<V> / D<A> / R<A> (bus current taken, sent back) / H<0|1> set them, 0 = off. B<n>: what follows an overvoltage, tried here in the sketch, not in the library:
//   0 nothing, the motor is off   1 phases tied together (three low sides on)
//   2 the same, chopped to stay under BL<A>: low sides off as soon as the current is above it
//   3 no cut: above BV<V> the current is turned into the d axis so that the windings burn what the wheel gives, BL<A>
// M<target>) and the simulator injects the faults (lost hall interrupts, swapped or unplugged wires, blocking loops).
//   4 the same, the braking current waits for the d current that burns its energy
//   5 one id for field weakening and braking, BL<A> in all: BW<V> phase voltage kept by field weakening (0 off), BV<V> as in 3
#include <SimpleFOC.h>

#ifndef ALIGN_V
#define ALIGN_V 0.8f
#endif

BLDCMotor motor = BLDCMotor(15);
BLDCDriver3PWM driver = BLDCDriver3PWM(9, 5, 6, 8);
HallSensor sensor = HallSensor(2, 3, 4, 15);
// 100 mV/A: +-25 A on the 5 V simulated ADC (12 bits by default)
InlineCurrentSense current_sense = InlineCurrentSense(100.0f, A0, A2);
void doA() { sensor.handleA(); }
void doB() { sensor.handleB(); }
void doC() { sensor.handleC(); }

float readBus() { return analogRead(17) * (20.0f * 5.0f / 4096); }
int brake = 0;
float brake_a = 10, brake_v = 30;
bool burning = false;
float fw_v = 0, id_fw = 0;
Commander command = Commander(Serial);
void doMotor(char* cmd) { command.motor(&motor, cmd); }

void doO(char* c) { float v = atof(c); motor.overcurrent_limit = v > 0 ? v : NOT_SET; }
void doV(char* c) { float v = atof(c); motor.overvoltage_limit = v > 0 ? v : NOT_SET; }
void doH(char* c) { motor.sensor_protection = atoi(c); }
void doD(char* c) { float v = atof(c); motor.bus_drive_limit = v > 0 ? v : NOT_SET; }
void doR(char* c) { float v = atof(c); motor.bus_brake_limit = v > 0 ? v : NOT_SET; }
void doB(char* c) {
  if (c[0] == 'L') brake_a = atof(c + 1);
  else if (c[0] == 'V') brake_v = atof(c + 1);
  else if (c[0] == 'W') fw_v = atof(c + 1);
  else brake = atoi(c);
}
void tiedPhases() {
  if (brake != 1 && brake != 2) return;
  static bool on = false;
  if (motor.motor_fault != fault_overvoltage) { on = false; return; }
  ABCurrent_s i = current_sense.getABCurrents(current_sense.getPhaseCurrents());
  bool want = brake == 1 || i.alpha * i.alpha + i.beta * i.beta < brake_a * brake_a;
  if (want && !on) driver.enable();   // enable() sets the three duty cycles to 0: low sides on
  if (!want && on) driver.disable();
  on = want;
}
void burnInWindings() {
  if (brake != 3 && brake != 4) return;
  float v = readBus();
  float e = fabsf(motor.shaft_velocity) / (17.17f * _SQRT3) / _RPM_TO_RADS;
  if (!burning && v > brake_v) burning = true;
  if (burning && (v < brake_v - 1 || motor.current_sp * motor.shaft_velocity >= 0)) burning = false;
  motor.feed_forward_current.d = 0;
  if (!burning || e < 0.1f) return;
  float iq = min(min(0.155f * brake_a * brake_a / e, fabsf(motor.current_sp)), brake_a);
  const float id = -sqrtf(brake_a * brake_a - iq * iq);
  if (brake == 4) iq = min(iq, 0.155f * (motor.current.d * motor.current.d + motor.current.q * motor.current.q) / e);
  motor.current_sp = motor.shaft_velocity > 0 ? -iq : iq;
  motor.feed_forward_current.d = id;
}


void oneId() {
  if (brake != 5) return;
  static unsigned long last = _micros();
  const unsigned long now = _micros();
  const float dt = min((now - last) * 1e-6f, 0.002f);
  last = now;
  const float w = motor.shaft_velocity, e = fabsf(w) / (17.17f * _SQRT3) / _RPM_TO_RADS;
  if (!motor.enabled) { id_fw = 0; motor.feed_forward_current.d = 0; return; }
  // field weakening: the voltage asked for is kept at fw_v
  const float u = sqrtf(motor.voltage.q * motor.voltage.q + motor.voltage.d * motor.voltage.d);
  id_fw = fw_v > 0 ? _constrain(id_fw + 60 * (fw_v - u) * dt, -0.95f * brake_a, 0.0f) : 0;
  float id = id_fw, iq = min(fabsf(motor.current_sp), sqrtf(brake_a * brake_a - id * id));
  // braking on a bus that rises: only the current whose energy the windings burn, the rest in the d axis
  const bool braking = motor.current_sp * w < 0;
  const float v = readBus();
  if (!burning && v > brake_v) burning = true;
  if (burning && v < brake_v - 1) burning = false;
  if (burning && braking && e > 0.1f) {
    iq = min(iq, 0.155f * brake_a * brake_a / e);
    id = min(id, -sqrtf(brake_a * brake_a - iq * iq));
  }
  motor.current_sp = motor.current_sp > 0 ? iq : -iq;
  motor.feed_forward_current.d = id;
}

void setup() {
  Serial.begin(115200);
  sensor.init();
  sensor.enableInterrupts(doA, doB, doC);
  motor.linkSensor(&sensor);
  driver.voltage_power_supply = 26;
  driver.init();
  motor.linkDriver(&driver);
  current_sense.linkDriver(&driver);
  current_sense.init();
  motor.linkCurrentSense(&current_sense);
  motor.voltage_sensor_align = ALIGN_V;  // 0.8 V: ~5 A in the 0.155 Ohm phases (bench value; friction needs it)
  motor.torque_controller = TorqueControlType::foc_current;
  motor.controller = MotionControlType::velocity;
  motor.PID_velocity.P = 0.4f;
  motor.PID_velocity.I = 1;
  motor.PID_velocity.D = 0;
  motor.LPF_velocity.Tf = 0.01f;
  motor.current_limit = 2;
  motor.voltage_limit = 4;
  motor.velocity_limit = 100;
  motor.useMonitoring(Serial);
  motor.init();
  motor.initFOC();
  motor.target = 0;
  motor.linkBusVoltage(readBus);
  command.add('M', doMotor, "motor");
  command.add('O', doO, "overcurrent [A]");
  command.add('V', doV, "overvoltage [V]");
  command.add('D', doD, "current taken from the bus [A]");
  command.add('R', doR, "current sent back to the bus [A]");
  command.add('H', doH, "sensor fault");
  command.add('B', doB, "after an overvoltage");
  Serial.println(F("Motor ready."));
  _delay(1000);
}

void loop() {
  motor.loopFOC();
  motor.move();
  tiedPhases();
  burnInWindings();
  oneId();
  command.run();
}
