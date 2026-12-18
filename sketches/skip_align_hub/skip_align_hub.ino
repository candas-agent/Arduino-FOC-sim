// Feature test: skip the sensor alignment with a stored zero angle and direction. The edge-case sketch (hub motor,
// hall sensors, inline current sense) with motor.sensor_direction and motor.zero_electric_angle set before initFOC(),
// from build settings (tests/examples.yaml): the right values (CCW, 2.0944 rad, found by the alignment of the
// edge-case sketch), or wrong ones.
#ifndef SKIP_DIRECTION
#define SKIP_DIRECTION Direction::CCW
#endif
#ifndef SKIP_ZERO
#define SKIP_ZERO 2.0944f
#endif
#include <SimpleFOC.h>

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
  motor.voltage_sensor_align = 0.8f;  // ~5 A in the 0.155 Ohm phases (bench value; friction needs it)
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
  // stored alignment: initFOC() skips the sensor alignment (values of a run of the edge-case sketch: CCW, 2.0944)
  motor.sensor_direction = SKIP_DIRECTION;
  motor.zero_electric_angle = SKIP_ZERO;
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
