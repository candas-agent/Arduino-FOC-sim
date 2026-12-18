// Feature test: motion_downsample with move(target).
// The motion control (move) runs once every motion_downsample + 1 calls; the target passed to move() must still be
// taken at every call (simplefoc/Arduino-FOC#404: it was dropped on the skipped calls, so a target that changes
// between two executed calls was never seen). Same hardware as the velocity_control hall example.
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
  // the feature under test: move() runs every 4th call
  motor.motion_downsample = 3;
  motor.useMonitoring(Serial);
  motor.init();
  motor.initFOC();
  command.add('T', doTarget, "target velocity");
  Serial.println(F("Motor ready."));
  _delay(1000);
}

// A new target is given to move() once, when it changes; the other calls use the stored motor.target (move()
// without argument). With the #404 bug the call that carries the new target is skipped 3 times out of 4 and the
// motor keeps the old target.
float last_target = 0;
void loop() {
  motor.loopFOC();
  if (target_velocity != last_target) {
    motor.move(target_velocity);
    last_target = target_velocity;
  } else {
    motor.move();
  }
  command.run();
}
