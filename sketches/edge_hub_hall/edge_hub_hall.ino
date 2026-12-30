// Edge-case test sketch: hoverboard hub motor (15 pole pairs, 26 V) with plain
// HallSensor interrupts on the three pins, inline current sense, foc_current torque control, velocity mode.
// Settings as in the edge-case campaign: velocity PI 0.4 / 1, velocity filter 10 ms, current limit 2 A, voltage
// limit 4 V. The scenarios drive it with the Commander motor commands ("M...": MC mode, MT torque type, ME enable,
// M<target>) and the simulator injects the faults (lost hall interrupts, swapped or unplugged wires, blocking loops).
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

Commander command = Commander(Serial);
void doMotor(char* cmd) { command.motor(&motor, cmd); }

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
  command.add('M', doMotor, "motor");
  Serial.println(F("Motor ready."));
  _delay(1000);
}

void loop() {
  motor.loopFOC();
  motor.move();
  command.run();
}
