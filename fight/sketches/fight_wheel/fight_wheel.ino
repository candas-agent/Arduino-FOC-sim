// One hoverboard wheel of a robot: hall sensors, current measurement, 10 cells in series (36 V). The commands choose the
// type of control: MC0 torque / MC1 velocity, MT0 voltage / MT2 current, MLC current limit [A], MLU voltage limit [V].
#include <SimpleFOC.h>
#include "../bus_guard.h"
#include "../phase_guard.h"

BLDCMotor motor = BLDCMotor(15, 0.155f, 17.17f, 0.0004f);
BLDCDriver3PWM driver = BLDCDriver3PWM(9, 5, 6, 8);
HallSensor sensor = HallSensor(2, 3, 4, 15);
// 28.8 mV/A on a 3.3 V, 12 bit ADC: +-57 A, the amplifier of a first generation hoverboard board (28 mA per step)
InlineCurrentSense current_sense = InlineCurrentSense(28.8f, A0, A2);
void doA() { sensor.handleA(); }
void doB() { sensor.handleB(); }
void doC() { sensor.handleC(); }
// bus voltage: divider by 20, 3.3 V, 12 bit. V<cut>, T<fades from>, Z<no braking from> [V]
BusGuard guard = BusGuard(17, 20.0f * 3.3f / 4096);
void onBus() { guard.watchdog(motor); }
PhaseGuard phases;  // P<A>: a wheel with a wire off is switched off, and tried again every 0.5 s
Commander command = Commander(Serial);
void doCut(char* cmd) { command.scalar(&guard.v_cut, cmd); }
void doTaper(char* cmd) { command.scalar(&guard.v_taper, cmd); }
void doConfirm(char* cmd) { command.scalar(&guard.confirm, cmd); }
void doZero(char* cmd) { command.scalar(&guard.v_zero, cmd); }
// restart after ME0 on a wheel that may still turn (ME1: enable() of the library alone)
// nominal voltage of the battery, 36 V at power-up: also the voltage limit of the motor
void doSupply(char* cmd) {
  driver.voltage_power_supply = driver.voltage_limit = atof(cmd);
  motor.updateVoltageLimit(driver.voltage_limit / _SQRT3);
}
void doPhases(char* cmd) { command.scalar(&phases.min_a, cmd); }
void doRestart(char* cmd) { if (!motor.enabled) guard.resume(motor); }
void doMotor(char* cmd) { command.motor(&motor, cmd); }

void setup() {
  Serial.begin(115200);
  sensor.init();
  sensor.enableInterrupts(doA, doB, doC);
  motor.linkSensor(&sensor);
  driver.voltage_power_supply = 36;
  driver.init();
  motor.linkDriver(&driver);
  current_sense.linkDriver(&driver);
  current_sense.init();
  motor.linkCurrentSense(&current_sense);
  motor.voltage_sensor_align = 0.8f;
  motor.foc_modulation = FOCModulationType::SpaceVectorPWM;
  motor.torque_controller = TorqueControlType::foc_current;
  motor.controller = MotionControlType::torque;
  motor.PID_velocity.P = 1;
  motor.PID_velocity.I = 5;
  motor.PID_velocity.D = 0;
  motor.PID_velocity.output_ramp = 0;
  motor.LPF_velocity.Tf = 0.01f;
  motor.current_limit = 15;
  motor.voltage_limit = 20.7f;  // 36 V / sqrt(3)
  motor.velocity_limit = 200;
  motor.useMonitoring(Serial);
  motor.tuneCurrentController(BANDWIDTH);
  motor.PID_current_q.output_ramp = motor.PID_current_d.output_ramp = 0;
  motor.init();
  motor.initFOC();
  motor.target = 0;
  command.add('M', doMotor, "motor");
  command.add('V', doCut, "bus: cut");
  command.add('T', doTaper, "bus: braking fades from");
  command.add('N', doConfirm, "bus: readings to cut");
  command.add('Z', doZero, "bus: no braking from");
  command.add('S', doSupply, "nominal voltage of the battery");
  command.add('P', doPhases, "open phase: judged above [A]");
  command.add('R', doRestart, "restart while turning");
  attachInterrupt(17, onBus, RISING);
  Serial.println(F("Motor ready."));
}

void loop() {
  motor.loopFOC();
  motor.move();
  if (phases.run(motor, current_sense)) guard.cut(motor, 500000UL);
  guard.run(motor);
  command.run();
}
