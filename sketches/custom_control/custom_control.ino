// Feature test MotionControlType::custom: the library example custom_motion_control (a user function, here a
// position P controller, returns the current setpoint) on the hardware of the current_control example: 11 pole pair
// gimbal motor, 12 V, Encoder(2, 3, 500), InlineCurrentSense(0.01 Ohm, x50, A0, A2). The library example itself uses
// a low-side current sense and board pin names (D4, D6...), which this simulator does not provide. Same controller,
// same commands: M<angle> sets the target, C sets the custom PID (CP, CI, CD).
#include <SimpleFOC.h>

BLDCMotor motor = BLDCMotor(11);
BLDCDriver3PWM driver = BLDCDriver3PWM(9, 5, 6, 8);
Encoder encoder = Encoder(2, 3, 500);
void doA() { encoder.handleA(); }
void doB() { encoder.handleB(); }
InlineCurrentSense current_sense = InlineCurrentSense(0.01f, 50.0f, A0, A2);

Commander command = Commander(Serial);
void doMotor(char* cmd) { command.motor(&motor, cmd); }

// custom PID controller instance for the custom control method (as in the example: P = 1, no I, no D)
PIDController custom_PID = PIDController(1.0f, 0, 0);
// custom motion control method: simple proportional position control, output = current setpoint
float positionPControl(FOCMotor* motor) {
  float error = motor->target - motor->shaft_angle;
  custom_PID.limit = motor->current_limit;
  return custom_PID(error);
}
void doPID(char* cmd) { command.pid(&custom_PID, cmd); }

void setup() {
  Serial.begin(115200);
  SimpleFOCDebug::enable(&Serial);
  encoder.init();
  encoder.enableInterrupts(doA, doB);
  motor.linkSensor(&encoder);
  driver.voltage_power_supply = 12;
  driver.init();
  motor.linkDriver(&driver);
  current_sense.linkDriver(&driver);

  motor.linkCustomMotionControl(positionPControl);
  motor.controller = MotionControlType::custom;
  motor.torque_controller = TorqueControlType::foc_current;
  // current loop as in the current_control example
  motor.PID_current_q.P = 5;
  motor.PID_current_q.I = 300;
  motor.PID_current_d.P = 5;
  motor.PID_current_d.I = 300;
  motor.LPF_current_q.Tf = 0.01f;
  motor.LPF_current_d.Tf = 0.01f;
  motor.current_limit = 1;

  motor.useMonitoring(Serial);
  motor.monitor_downsample = 0;  // disabled initially, as in the example
  motor.monitor_variables = _MON_TARGET | _MON_VEL | _MON_ANGLE;
  command.add('M', doMotor, "motor");
  command.add('C', doPID, "custom PID");

  current_sense.init();
  motor.linkCurrentSense(&current_sense);
  motor.init();
  motor.initFOC();
  motor.target = 0;
  Serial.println(F("Motor ready."));
  _delay(1000);
}

void loop() {
  motor.loopFOC();
  motor.move();
  motor.monitor();
  command.run();
}
