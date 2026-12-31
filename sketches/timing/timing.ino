// Computing time of the library (suite/timing.py, docs/timing.md): the loop of a program, loopFOC() then move(), for each
// control mode, motor, driver and sensor, and the interrupts of the sensors. Compiled as for a board, run in an emulator
// that counts the cycles. The motor is not simulated: it turns at a constant speed, one way then the other, with the
// currents that go with its angle. The library is used through its public functions only.
//
// Not counted: the registers of the processor. The functions of the library that write the PWM and read the ADC are
// replaced below by a write and a read in memory.
#include <SimpleFOC.h>
#include <initializer_list>

// ---- the hardware functions, in memory ----
static volatile uint16_t adc[4];     // by pin: 1, 2, 3
static volatile uint32_t compare_values[4];
static const float ADC_VOLTS = 3.3f / 4096.0f;
static const uint32_t PWM_TOP = 2000;
static inline void setCompare(int channel, float duty) { compare_values[channel] = (uint32_t)(duty * PWM_TOP); }

float _readADCVoltageInline(const int pin, const void*) { return adc[pin & 3] * ADC_VOLTS; }
float _readADCVoltageLowSide(const int pin, const void*) { return adc[pin & 3] * ADC_VOLTS; }
void _writeDutyCycle2PWM(float a, float b, void*) { setCompare(0, a); setCompare(1, b); }
void _writeDutyCycle3PWM(float a, float b, float c, void*) { setCompare(0, a); setCompare(1, b); setCompare(2, c); }
void _writeDutyCycle4PWM(float a, float b, float c, float d, void*) { setCompare(0, a); setCompare(1, b); setCompare(2, c); setCompare(3, d); }
void _writeDutyCycle6PWM(float a, float b, float c, PhaseState* state, void*) {
  setCompare(0, state[0] == PhaseState::PHASE_OFF ? 0 : a);
  setCompare(1, state[1] == PhaseState::PHASE_OFF ? 0 : b);
  setCompare(2, state[2] == PhaseState::PHASE_OFF ? 0 : c);
}

// ---- the hardware ----
static const int POLE_PAIRS = 7;
static const float STEP = 0.05f;     // [rad] of the shaft in one loop of 1 ms: 50 rad/s
struct ReadySensor : Sensor {        // an angle that is ready in memory: the time of a bus (SPI, I2C) is not counted
  float angle = 0;
  float getSensorAngle() override { return angle; }
} magnetic;
HallSensor hall(17, 18, 19, POLE_PAIRS);
Encoder encoder(20, 21, 500);
BLDCDriver3PWM driver3(1, 2, 3, 4);
BLDCDriver6PWM driver6(1, 2, 3, 4, 5, 6);
StepperDriver4PWM driver4(1, 2, 3, 4);
InlineCurrentSense inline2(0.01f, 20.0f, 1, 2), inline3(0.01f, 20.0f, 1, 2, 3), inline_stepper(0.01f, 20.0f, 1, 2), inline_hybrid(0.01f, 20.0f, 1, 2, 3);
LowsideCurrentSense lowside(0.01f, 20.0f, 1, 2);
BLDCMotor bldc(POLE_PAIRS, 0.5f, 100, 0.0005f);
StepperMotor stepper(POLE_PAIRS, 0.5f, 100, 0.0005f);
HybridStepperMotor hybrid(POLE_PAIRS, 0.5f, 100, 0.0005f);
Commander command(Serial);
static void onMotor(char* text) { command.motor(&bldc, text); }

// ---- the results, read by suite/timing.py ----
static const int LOOPS = 64;         // half of them one way, half the other way
static const int ROWS_MAX = 48;
struct Row { const char* name; uint32_t mean_x100, longest; };
Row timing_rows[ROWS_MAX];
uint32_t timing_count = 0;
static uint32_t empty_cost;

template <class Action> static __attribute__((noinline)) uint32_t cyclesOf(Action& action) {
  const uint32_t start = sim_cycles();
  action();
  return sim_cycles() - start - empty_cost;
}
template <class Prepare, class Action> static void measure(const char* name, Prepare prepare, Action action) {
  uint32_t sum = 0, longest = 0;
  for (int i = -8; i < LOOPS; i++) {  // the first loops are not counted: the filters start
    prepare(i);
    const uint32_t cycles = cyclesOf(action);
    if (i < 0) continue;
    sum += cycles;
    if (cycles > longest) longest = cycles;
  }
  if (timing_count < ROWS_MAX) timing_rows[timing_count++] = {name, sum * 100 / LOOPS, longest};
}

static float shaftAngle(int i) { return STEP * (i < LOOPS / 2 ? i - LOOPS / 4 : LOOPS * 3 / 4 - i); }  // through 0, both ways
static int hallPins(int sector) {     // returns the number of the sensor that has its edge at the start of this sector
  static const uint8_t STATES[6] = {1, 5, 4, 6, 2, 3}, EDGES[6] = {1, 0, 2, 1, 0, 2};
  sector = (sector % 6 + 6) % 6;
  const uint8_t s = STATES[sector];
  sim_pin(17, s & 4); sim_pin(18, s & 2); sim_pin(19, s & 1);
  return EDGES[sector];
}
static void hallInterrupt(int which) { if (which == 0) hall.handleA(); else if (which == 1) hall.handleB(); else hall.handleC(); }
static int hall_edge;
static uint32_t noise = 1;
static void place(int i, bool two_coils) {       // 1 ms later: the angle, and 1 A of torque with a few steps of ADC noise
  delay(1);
  const float shaft = shaftAngle(i), electrical = shaft * POLE_PAIRS;
  magnetic.angle = shaft < 0 ? shaft + _2PI : shaft;
  for (int k = 0; k < 3; k++) {
    noise ^= noise << 13; noise ^= noise >> 17; noise ^= noise << 5;
    const float current = -sinf(electrical - k * (two_coils ? _PI_2 : _120_D2R));
    adc[k + 1] = 2048 + (int)(current * 0.01f * 20.0f / ADC_VOLTS) + (int)(noise >> 8) % 7 - 3;
  }
}

template <class Motor> static void ready(Motor& motor, Sensor& sensor, CurrentSense* sense) {
  motor.linkSensor(&sensor);
  if (sense) motor.linkCurrentSense(sense);
  motor.sensor_direction = Direction::CW;       // as after initFOC()
  motor.zero_electric_angle = 0;
  motor.motor_status = FOCMotorStatus::motor_ready;
  motor.foc_modulation = FOCModulationType::SpaceVectorPWM;
  motor.controller = MotionControlType::torque;
  motor.torque_controller = TorqueControlType::voltage;
  motor.target = 1;
}
template <class Motor> static void timeLoopFOC(const char* name, Motor& motor, bool two_coils = false) {
  measure(name, [&](int i) {
    place(i, two_coils);
    hallPins((int)floorf(shaftAngle(i) * POLE_PAIRS / _PI_3));
    for (int k = 0; k < 3; k++) hallInterrupt(k);
    sim_pin(20, i & 1); sim_pin(21, i & 2);
    encoder.handleA();
    motor.move();
  }, [&]() { motor.loopFOC(); });
}
template <class Motor> static void timeMove(const char* name, Motor& motor) {
  measure(name, [&](int i) { place(i, false); motor.loopFOC(); }, [&]() { motor.move(); });
}
template <class Motor, class Driver> static void prepareMotor(Motor& motor, Driver& driver) {
  driver.voltage_power_supply = 24;
  driver.init();
  motor.linkDriver(&driver);
  motor.voltage_limit = 12; motor.current_limit = 2; motor.velocity_limit = 100;
  motor.init();
  motor.enable();
}

void setup() {
  auto nothing = []() {};
  empty_cost = 0;
  cyclesOf(nothing);
  empty_cost = cyclesOf(nothing);

  for (int k = 1; k < 4; k++) adc[k] = 2048;     // no current: the zero of the current sense
  prepareMotor(bldc, driver3);
  prepareMotor(stepper, driver4);
  prepareMotor(hybrid, driver3);
  driver6.voltage_power_supply = 24;
  driver6.init();
  for (InlineCurrentSense* s : {&inline2, &inline3}) { s->linkDriver(&driver3); s->init(); }
  inline_stepper.linkDriver(&driver4); inline_stepper.init();
  inline_hybrid.linkDriver(&driver3); inline_hybrid.driver_type = DriverType::Hybrid; inline_hybrid.init();
  lowside.linkDriver(&driver6); lowside.init();
  for (int pin = 17; pin < 22; pin++) sim_pin(pin, false);
  hallPins(0);
  hall.init();
  encoder.init();

  ready(bldc, magnetic, &inline2);
  timeLoopFOC("loopFOC, voltage", bldc);
  bldc.foc_modulation = FOCModulationType::SinePWM;
  timeLoopFOC("loopFOC, voltage, sine modulation", bldc);
  bldc.foc_modulation = FOCModulationType::Trapezoid_120;
  timeLoopFOC("loopFOC, voltage, trapezoid 120", bldc);
  bldc.foc_modulation = FOCModulationType::SpaceVectorPWM;
  bldc.torque_controller = TorqueControlType::estimated_current;
  timeLoopFOC("loopFOC, estimated_current", bldc);
  bldc.torque_controller = TorqueControlType::dc_current;
  timeLoopFOC("loopFOC, dc_current", bldc);
  bldc.torque_controller = TorqueControlType::foc_current;
  timeLoopFOC("loopFOC, foc_current", bldc);
  bldc.linkCurrentSense(&inline3);
  timeLoopFOC("loopFOC, foc_current, three current sensors", bldc);
  bldc.linkCurrentSense(&inline2);
  bldc.linkSensor(&hall);
  timeLoopFOC("loopFOC, foc_current, hall sensors", bldc);
  bldc.linkSensor(&encoder);
  timeLoopFOC("loopFOC, foc_current, encoder", bldc);
  bldc.linkSensor(&magnetic);
  bldc.linkDriver(&driver6);
  bldc.linkCurrentSense(&lowside);
  driver6.enable();
  timeLoopFOC("loopFOC, foc_current, 6PWM and low-side sense", bldc);
  bldc.linkDriver(&driver3);
  bldc.linkCurrentSense(&inline2);

  ready(stepper, magnetic, &inline_stepper);
  timeLoopFOC("loopFOC, stepper, voltage", stepper, true);
  stepper.torque_controller = TorqueControlType::foc_current;
  timeLoopFOC("loopFOC, stepper, foc_current", stepper, true);
  ready(hybrid, magnetic, &inline_hybrid);
  timeLoopFOC("loopFOC, hybrid stepper, voltage", hybrid, true);
  hybrid.torque_controller = TorqueControlType::foc_current;
  timeLoopFOC("loopFOC, hybrid stepper, foc_current", hybrid, true);

  timeMove("move, torque", bldc);
  bldc.controller = MotionControlType::velocity; bldc.target = 50;
  timeMove("move, velocity", bldc);
  bldc.controller = MotionControlType::angle; bldc.target = 1;
  timeMove("move, angle", bldc);
  bldc.controller = MotionControlType::angle_nocascade;
  timeMove("move, angle_nocascade", bldc);
  bldc.controller = MotionControlType::velocity_openloop; bldc.target = 50;
  timeMove("move, velocity_openloop", bldc);
  bldc.controller = MotionControlType::angle_openloop; bldc.target = 1000;
  timeMove("move, angle_openloop", bldc);

  // an edge of a sensor, then the loop of a program: the interrupt does not find its code ready in the cache of the flash
  bldc.controller = MotionControlType::torque; bldc.target = 1;
  measure("interrupt of a hall sensor", [](int i) { place(i, false); bldc.loopFOC(); hall_edge = hallPins(i); }, []() { hallInterrupt(hall_edge); });
  measure("interrupt of an encoder", [](int i) { place(i, false); bldc.loopFOC(); sim_pin(20, i & 1); sim_pin(21, i & 2); }, []() { encoder.handleA(); });
  command.add('M', onMotor, "motor");
  measure("Commander, nothing received", [](int i) { place(i, false); bldc.loopFOC(); }, []() { command.run(); });
}

void loop() {}
