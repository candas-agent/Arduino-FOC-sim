// Feature test: velocity control in voltage mode with the phase resistance given (estimated current control:
// the velocity PI outputs a current, turned into a voltage with the resistance), default current limit.
// simplefoc/Arduino-FOC#118: the limits of this mode were wrong before 4acf3d6 (and the default current limit was
// 0.2 A). Same hardware as the velocity_control hall example.
#include <SimpleFOC.h>

BLDCMotor motor = BLDCMotor(11);
BLDCDriver3PWM driver = BLDCDriver3PWM(9, 5, 6, 8);
HallSensor sensor = HallSensor(2, 3, 4, 11);
void doA() { sensor.handleA(); }
void doB() { sensor.handleB(); }
void doC() { sensor.handleC(); }

float target_velocity = 0;
Commander command = Commander(Serial);
void doTarget(char* cmd) { command.scalar(&target_velocity, cmd); }

void setup() {
  Serial.begin(115200);
  sensor.init();
  sensor.enableInterrupts(doA, doB, doC);
  motor.linkSensor(&sensor);
  driver.voltage_power_supply = 12;
  driver.init();
  motor.linkDriver(&driver);
  motor.voltage_sensor_align = 3;
  motor.controller = MotionControlType::velocity;
  motor.PID_velocity.P = 0.2f;
  motor.PID_velocity.I = 2;
  motor.PID_velocity.D = 0;
  motor.voltage_limit = 6;
  motor.PID_velocity.output_ramp = 1000;
  motor.LPF_velocity.Tf = 0.01f;
  // the feature under test: resistance of the simulated motor (tests/motors.yaml), current limit left default
  motor.phase_resistance = 5;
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
