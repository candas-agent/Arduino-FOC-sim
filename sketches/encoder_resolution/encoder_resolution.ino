// Feature test: encoder resolution. The library example velocity_control (encoder) with the encoder resolution set
// at build time (ENCODER_PPR, tests/examples.yaml gives 500, 2048 or 16384 lines per turn; the simulated encoder has
// the same). A high resolution makes large counts per turn and short times between edges; a low one a coarse speed
// estimate. Index on a pin-change listener as in the library example.
#include <SimpleFOC.h>
#include <PciManager.h>
#include <PciListenerImp.h>

#ifndef ENCODER_PPR
#define ENCODER_PPR 2048
#endif

BLDCMotor motor = BLDCMotor(11);
BLDCDriver3PWM driver = BLDCDriver3PWM(9, 5, 6, 8);
Encoder encoder = Encoder(2, 3, ENCODER_PPR, A0);
void doA(){encoder.handleA();}
void doB(){encoder.handleB();}
void doIndex(){encoder.handleIndex();}
PciListenerImp listenerIndex(encoder.index_pin, doIndex);

float target_velocity = 0;
Commander command = Commander(Serial);
void doTarget(char* cmd) { command.scalar(&target_velocity, cmd); }

void setup() {
  encoder.init();
  encoder.enableInterrupts(doA, doB);
  PciManager.registerListener(&listenerIndex);
  motor.linkSensor(&encoder);
  driver.voltage_power_supply = 12;
  driver.init();
  motor.linkDriver(&driver);
  motor.voltage_sensor_align = 3;
  motor.velocity_index_search = 3;
  motor.controller = MotionControlType::velocity;
  motor.PID_velocity.P = 0.2f;
  motor.PID_velocity.I = 20;
  motor.PID_velocity.D = 0;
  motor.voltage_limit = 6;
  motor.PID_velocity.output_ramp = 1000;
  motor.LPF_velocity.Tf = 0.01f;
  Serial.begin(115200);
  motor.useMonitoring(Serial);
  motor.init();
  motor.initFOC();
  command.add('T', doTarget, "target velocity");
  Serial.println(F("Motor ready."));
  _delay(1000);
}

void loop() {
  motor.loopFOC();
  motor.move(target_velocity);
  command.run();
}
