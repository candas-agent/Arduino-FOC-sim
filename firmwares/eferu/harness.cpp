// Runs the EFeru hoverboard firmware (its own main(), control interrupt and generated controller, unmodified) on two
// simulated hub motors. Usage: eferu key=value ... "@time key=value" ... ; keys: see set().
// Built with -DINTERLEAVED: for forks that measure and control one motor per interrupt, alternately.
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <map>
#include <memory>
#include <string>
#include <vector>
#include <algorithm>
#include "plant.h"
#include "stm32f1xx_hal.h"
extern "C" {
#include "defines.h"
#include "config.h"
#include "BLDC_controller.h"
#include "util.h"
#ifdef INTERLEAVED
#include "bldc.h"
extern motor_t motorL, motorR;
#endif
int eferu_main(void);
#ifndef INTERLEAVED
void DMA1_Channel1_IRQHandler(void);  // both motors in one interrupt
#else
void ADC1_2_IRQHandler(void);         // one motor per interrupt
void TIM1_UP_IRQHandler(void);
void MX_ADC3_Init(void) {}
void MX_TIM8_Init(void) {}
void MX_TIM1_Init(void) {}
void SEGGER_RTT_Init(void) {}
ADC_TypeDef sim_adc1 = {0, 0, ADC_CR2_JEXTTRIG | ADC1_2_EXTERNALTRIGINJEC_T8_CC4, 0, 0}, sim_adc2, sim_adc3;
DWT_Type sim_dwt;
CoreDebug_Type sim_coredebug;
IWDG_TypeDef sim_iwdg;
DBGMCU_TypeDef sim_dbgmcu;
SimCore sim_core;
uint32_t SystemCoreClock = 64000000;
#endif
GPIO_TypeDef sim_gpioa, sim_gpiob, sim_gpioc;
TIM_TypeDef sim_tim1, sim_tim2, sim_tim8;
DMA_TypeDef sim_dma1;
volatile adc_buf_t adc_buffer;
TIM_HandleTypeDef htim_left, htim_right;
ADC_HandleTypeDef hadc1, hadc2;
#ifdef INTERLEAVED
ADC_HandleTypeDef hadc3;
#endif
I2C_HandleTypeDef hi2c2;
static DMA_HandleTypeDef rx2, tx2, rx3, tx3;
UART_HandleTypeDef huart2 = {&rx2, &tx2, {0, 0}, &huart2.inst}, huart3 = {&rx3, &tx3, {0, 0}, &huart3.inst};
volatile uint32_t timeoutCntGen = 20;
volatile uint8_t timeoutFlgGen = 0;
uint8_t nunchuk_data[6];
extern uint8_t enable, ctrlModReq, ctrlModReqRaw, timeoutFlgSerial;
extern volatile int pwml, pwmr;
extern int16_t batVoltage, speedAvgAbs;
extern P rtP_Left, rtP_Right;
extern ExtY rtY_Left, rtY_Right;
extern ExtU rtU_Left, rtU_Right;
extern DW rtDW_Left, rtDW_Right;
// not simulated: peripheral set-up, flash
void MX_GPIO_Init(void) {}
void MX_TIM_Init(void) {}
void MX_TIM2_Init(void) {}
static int adc_on = 0;  // the control interrupt starts with the ADC
void MX_ADC1_Init(void) {}
void MX_ADC2_Init(void) { adc_on = 1; }
void UART2_Init(void) {}
void UART3_Init(void) {}
uint16_t EE_Init(void) { return 0; }
uint16_t EE_ReadVariable(uint16_t, uint16_t* d) { *d = 0; return 1; }  // empty flash: settings of config.h
uint16_t EE_WriteVariable(uint16_t, uint16_t) { return 0; }
}

static PlantParams PP;
static std::unique_ptr<Plant> M[2];  // 0 left, 1 right
static const double Ts = 1.0 / PWM_FREQ;
static double t = 0, tend = 5;
// currents: counts per amp of the board. Phases: R_ds_on 10.8 / 11.4 mOhm x 2.5 (bench, multimeter); battery side:
// 2 x 7 mOhm shunts x 10.5 (published schematic), RC filter 9.6 kOhm x 100 nF
static double ga = 33.5, gb = 35.4, gdc = 45.7, taudc = 0.96e-3;
static double cmd_speed = 0, cmd_steer = 0, link = 1, link_dt = 0.02, button = 0, mode = -1, imax = 0, nmax = 0, fw = -1, fwhi = 0;
static double hall_stuck = 0, hall_level = 0, open_phase = 0, glitch = 0, single = 0;
// INTERLEAVED firmwares: 1 = the two timers count in phase, so each motor's trigger is missed every other period
static double inphase = 0, notest = 0;  // notest = 1: no hall detection at start-up (about 30 s)
static int hallmap = 7;  // wiring of the halls that matches the phases (id = 0 at steady speed)
static bool powered = true;
static double idc[2] = {0, 0}, isup_prev[2] = {0, 0};
static FILE* trace = nullptr;
static double dec = 16;
struct Ev { double t; std::string k; double v; };
static std::vector<Ev> evs;
static size_t evi = 0;

static const std::map<std::string, double PlantParams::*> KEYS = {
  {"vbus", &PlantParams::vbus}, {"cbus", &PlantParams::cbus}, {"rsup", &PlantParams::rsup}, {"isink", &PlantParams::isink},
  {"isrc", &PlantParams::isrc}, {"R", &PlantParams::R}, {"Ld", &PlantParams::Ld}, {"Lq", &PlantParams::Lq},
  {"kv", &PlantParams::kv}, {"J", &PlantParams::J}, {"B", &PlantParams::B}, {"tc", &PlantParams::tc}, {"tl", &PlantParams::tl},
  {"noise", &PlantParams::noise}, {"hoff", &PlantParams::hoff}, {"lsat", &PlantParams::lsat}, {"isat", &PlantParams::isat},
  {"td", &PlantParams::td}, {"tsw", &PlantParams::tsw}, {"hdiv", &PlantParams::hdiv}, {"rds", &PlantParams::rds}};

static double tset = 0, ctyp = -1, adv = -1, alo = -1, ahi = -1, flo = -1;
// dump=<file> dump_t=<s> dump_n=<steps>: state and parameters of both controllers before the step at dump_t, then the
// inputs and outputs of each step, raw structures. Replayed on a board to time the controller (foc-testbench eferucost).
static FILE* dumpf = nullptr;
static double dump_t = 0, dump_n = 512;
static int dump_k = -1;
static double chan[14] = {0};  // iBUS channels 0..1000; 1 and 2 follow steer and speed
static void set(const std::string& k, double v) {
  if (k == "tset") { tset = v; return; } if (k == "ctyp") { ctyp = v; return; } if (k == "adv") { adv = v; return; } if (k == "alo") { alo = v; return; } if (k == "ahi") { ahi = v; return; } if (k == "flo") { flo = v; return; }
  if (k == "dump_t") { dump_t = v; return; } if (k == "dump_n") { dump_n = v; return; }
  if (k == "speed") cmd_speed = v; else if (k == "steer") cmd_steer = v;        // serial command, -1000..1000
  else if (k == "link") link = v;                                               // 0: no more serial frames
  else if (k == "link_dt") link_dt = v;                                         // time between frames [s]
  else if (k == "button") button = v;                                           // power button held
  else if (k == "mode") mode = v;                                               // 1 voltage, 2 speed, 3 torque
  else if (k == "imax") imax = v; else if (k == "nmax") nmax = v;               // I_MOT_MAX [A], N_MOT_MAX [rpm]
  else if (k == "fw") fw = v; else if (k == "fwhi") fwhi = v;                   // field weakening [A], FIELD_WEAK_HI
  else if (k == "tend") tend = v; else if (k == "dec") dec = v;
  else if (k == "hallmap") hallmap = (int)v;
  else if (k == "hall_stuck") hall_stuck = v; else if (k == "hall_level") hall_level = v;  // left motor: bits A 4 B 2 C 1
  else if (k == "glitch") glitch = v;                                           // left: n control periods of wrong level on A
  else if (k == "open_phase") open_phase = v;                                   // left: bit mask of phases cut from the bridge
  else if (k == "single") single = v; else if (k == "inphase") inphase = v; else if (k == "notest") notest = v;
  else if (k == "ga") ga = v; else if (k == "gb") gb = v; else if (k == "gdc") gdc = v;
  else if (k.compare(0, 2, "ch") == 0 && atoi(k.c_str() + 2) > 2 && atoi(k.c_str() + 2) <= 14)  // iBUS channels 3..14
    chan[atoi(k.c_str() + 2) - 1] = v;
  else if (k == "w0") { for (auto& m : M) if (m) m->w = (&m == &M[1] ? -v : v); }  // speed imposed now [rad/s]
  else {
    auto it = KEYS.find(k);
    if (it == KEYS.end()) { fprintf(stderr, "unknown key %s\n", k.c_str()); exit(2); }
    const bool half = k == "cbus" || k == "isink" || k == "isrc", twice = k == "rsup";  // each motor: half of the supply
    v = half ? v / 2 : twice ? v * 2 : v;
    PP.*(it->second) = v;
    for (auto& m : M) if (m) m->P.*(it->second) = v;
    if (k == "tl") for (auto& m : M) if (m) m->P.tl = (&m == &M[1] ? -v : v);  // constant torque against forward
  }
}

static int hallIn(int i) {  // halls as the firmware wants them: a permutation of the wires, and their polarity
  static const int perm[6][3] = {{0, 1, 2}, {0, 2, 1}, {1, 0, 2}, {1, 2, 0}, {2, 0, 1}, {2, 1, 0}};
  const int c = M[i]->hallCode(), b[3] = {c >> 2 & 1, c >> 1 & 1, c & 1}, *p = perm[hallmap % 6];
  int r = b[p[0]] << 2 | b[p[1]] << 1 | b[p[2]];
  return hallmap >= 6 ? r ^ 7 : r;
}
static uint16_t adc(double v) { return (uint16_t)std::min(4095.0, std::max(0.0, std::floor(v + 0.5))); }

static void send(DMA_HandleTypeDef* d, const void* p, unsigned n) {
  for (unsigned k = 0; k < n; k++) { if (d->pos >= d->len) d->pos = 0; d->buf[d->pos++] = ((const uint8_t*)p)[k]; }
}
static void uartFrame() {
#ifdef CONTROL_IBUS
  if (!huart3.hdmarx->buf) return;
  SerialCommand c = {IBUS_LENGTH, IBUS_COMMAND, {0}, 0, 0};
  chan[0] = 500 + cmd_steer / 2; chan[1] = 500 + cmd_speed / 2;
  uint16_t sum = 0xFFFF - IBUS_LENGTH - IBUS_COMMAND;
  for (int i = 0; i < IBUS_NUM_CHANNELS; i++) {
    const unsigned v = 1000 + (unsigned)chan[i];
    c.channels[2 * i] = v & 255; c.channels[2 * i + 1] = v >> 8;
    sum -= (v & 255) + (v >> 8);
  }
  c.checksuml = sum & 255; c.checksumh = sum >> 8;
  send(huart3.hdmarx, &c, sizeof c);
  usart3_rx_check();
#else
  if (!huart2.hdmarx->buf) return;
  SerialCommand c;
  c.start = SERIAL_START_FRAME; c.steer = (int16_t)cmd_steer; c.speed = (int16_t)cmd_speed;
  c.checksum = (uint16_t)(c.start ^ c.steer ^ c.speed);
  send(huart2.hdmarx, &c, sizeof c);
  usart2_rx_check();
#endif
}

static void setHalls() {
  int h[2] = {hallIn(0), hallIn(1)};
  h[0] = (h[0] & ~(int)hall_stuck) | ((int)hall_level & (int)hall_stuck);
  if (glitch > 0) { h[0] ^= 4; glitch--; }
  sim_gpiob.IDR = (h[0] & 4 ? 0 : LEFT_HALL_U_PIN) | (h[0] & 2 ? 0 : LEFT_HALL_V_PIN) | (h[0] & 1 ? 0 : LEFT_HALL_W_PIN) | GPIO_PIN_12;
  sim_gpioc.IDR = (h[1] & 4 ? 0 : RIGHT_HALL_U_PIN) | (h[1] & 2 ? 0 : RIGHT_HALL_V_PIN) | (h[1] & 1 ? 0 : RIGHT_HALL_W_PIN);
  sim_gpioa.IDR = GPIO_PIN_6;  // hardware overcurrent inputs (PA6, PB12) released
}
static TIM_TypeDef* const TIMS[2] = {&sim_tim8, &sim_tim1};
static double pk[2] = {0, 0}, vpk = 0;
static void runMotorPlant(int i, bool on, double a, double b, double c) {  // one PWM period
  static const double res = 64000000 / 2 / PWM_FREQ;
  Plant& m = *M[i];
  m.setDuty(a / res, b / res, c / res);
  m.setPhaseEnable(on ? 7 & ~(i == 0 ? (int)open_phase : 0) : 0);
  if (!(i == 1 && single)) m.advance(Ts);
  double x, y, z;
  m.phaseCurrents(x, y, z);
  pk[i] = std::max({pk[i], std::fabs(x), std::fabs(y), std::fabs(z)});
  idc[i] += ((m.isup_acc - isup_prev[i]) / Ts - idc[i]) * (1 - std::exp(-Ts / taudc));
  isup_prev[i] = m.isup_acc;
  vpk = std::max(vpk, m.vb);
}
// both MOSFETs off: the node sits at a rail, the amplifier saturates
static double phaseSense(int i, int x, double sampled) {
  Plant& m = *M[i];
  double c[3]; m.phaseCurrents(c[0], c[1], c[2]);
  if (!m.phaseEnabled(x)) return std::fabs(c[x]) < 0.05 ? 0.0 : c[x] > 0 ? 1e3 : -1e3;
  return sampled;
}
static void setSlowAdc() {
  adc_buffer.batt1 = adc((M[0]->vb + M[1]->vb) / 2 * 100 * BAT_CALIB_ADC / BAT_CALIB_REAL_VOLTAGE);
  adc_buffer.temp = TEMP_CAL_LOW_ADC;
}

#ifndef INTERLEAVED
// The phase currents sampled at the start of a period give the duty cycles of the next one.
static void control() {
  for (int i = 0; i < 2; i++) runMotorPlant(i, powered && (TIMS[i]->BDTR & TIM_BDTR_MOE), TIMS[i]->CCR1, TIMS[i]->CCR2, TIMS[i]->CCR3);
  // tset [us]: settling time constant of the amplifier after the low side turns on; sampled at the middle of that window
  auto ph = [](int i, int x) {
    double v = phaseSense(i, x, x == 0 ? M[i]->adc_a : x == 1 ? M[i]->adc_b : M[i]->adc_c);
    if (tset > 0) { const double w = (1 - M[i]->duty(x)) * 31.25 - 0.75; v *= w <= 0 ? 0 : 1 - std::exp(-w / tset); }
    return v;
  };
  adc_buffer.rlA = adc(2016 - ga * ph(0, 0)); adc_buffer.rlB = adc(2010 - gb * ph(0, 1));
  adc_buffer.rrB = adc(2021 - ga * ph(1, 1)); adc_buffer.rrC = adc(2008 - gb * ph(1, 2));
  adc_buffer.dcl = adc(1960 + gdc * idc[0]); adc_buffer.dcr = adc(1955 + gdc * idc[1]);
  setSlowAdc();
  setHalls();
  if (!(powered && adc_on)) return;
  static P p0[2];
  if (dumpf && dump_k < 0 && t >= dump_t) {
    p0[0] = rtP_Left; p0[1] = rtP_Right;
    for (P* q : {&rtP_Left, &rtP_Right}) fwrite(q, sizeof *q, 1, dumpf);
    for (DW* q : {&rtDW_Left, &rtDW_Right}) fwrite(q, sizeof *q, 1, dumpf);
    dump_k = 0;
  }
  DMA1_Channel1_IRQHandler();
  if (dumpf && dump_k >= 0) {
    for (ExtU* q : {&rtU_Left, &rtU_Right}) fwrite(q, sizeof *q, 1, dumpf);
    for (ExtY* q : {&rtY_Left, &rtY_Right}) fwrite(q, sizeof *q, 1, dumpf);
    if (memcmp(&p0[0], &rtP_Left, sizeof(P)) || memcmp(&p0[1], &rtP_Right, sizeof(P))) { fprintf(stderr, "dump: parameters changed\n"); exit(3); }
    if (++dump_k >= (int)dump_n) { fclose(dumpf); dumpf = nullptr; }
  }
}
static bool bridgeOn(int i) { return TIMS[i]->BDTR & TIM_BDTR_MOE; }
#else
// One motor per interrupt, its duty cycles applied half a period after the sample: over the period that starts at the
// sample, the average of the old and new duty cycles. A motor whose trigger is missed keeps its duty cycles.
static const uint32_t BRIDGE = TIM_CCER_CC1E | TIM_CCER_CC1NE | TIM_CCER_CC2E | TIM_CCER_CC2NE | TIM_CCER_CC3E | TIM_CCER_CC3NE;
static bool bridgeOn(int i) { return (TIMS[i]->BDTR & TIM_BDTR_MOE) && (TIMS[i]->CCER & BRIDGE); }
static void control() {
  static uint32_t old[2][3];
  static double fed = 0, seed = 1;
  static bool dog = false;
  if (notest) for (motor_t* m : {&motorL, &motorR}) if (m->test == 4) m->test = m->state = 7;  // default hall table kept
  static bool started = false;
  if (adc_on && !started) { started = true; for (auto* x : TIMS) { x->CCER = BRIDGE; x->BDTR = TIM_BDTR_MOE; } }  // PWM start
  for (auto* x : TIMS) x->SR = 0;
  adc_buffer.onoff = button ? 4000 : 0;
  setSlowAdc();
  setHalls();
  bool done = false;
  for (int i = 0; i < 2; i++) {
    TIM_TypeDef* T = TIMS[i];
    if (T->BDTR & TIM_BDTR_AOE) T->BDTR |= TIM_BDTR_MOE;  // automatic output enable, at the update event
    old[i][0] = T->CCR1; old[i][1] = T->CCR2; old[i][2] = T->CCR3;
  }
  for (int i = 0; i < 2; i++) {
    TIM_TypeDef* T = TIMS[i];
    const bool mine = (sim_adc1.CR2 & ADC_CR2_JEXTSEL) == (i ? ADC1_2_3_EXTERNALTRIGINJEC_T1_CC4 : ADC1_2_EXTERNALTRIGINJEC_T8_CC4);
    if (powered && adc_on && mine && (T->BDTR & TIM_BDTR_MOE) && !(inphase && done)) {
      M[i]->setPhaseEnable(powered && bridgeOn(i) ? 7 & ~(i == 0 ? (int)open_phase : 0) : 0);
      double c[3]; M[i]->phaseCurrents(c[0], c[1], c[2]);
      auto noisy = [&](double v) {  // repeatable, about gaussian
        double g = -6;
        for (int k = 0; k < 12; k++) { seed = std::fmod(seed * 16807, 2147483647); g += seed / 2147483647; }
        return v + PP.noise * g;
      };
      const int x = i ? 1 : 0, y = i ? 2 : 1;
      sim_adc1.JDR1 = adc((i ? 2021 : 2016) - ga * phaseSense(i, x, noisy(c[x])));
      sim_adc2.JDR1 = adc((i ? 2008 : 2010) - gb * phaseSense(i, y, noisy(c[y])));
      sim_adc3.JDR1 = adc((i ? 1955 : 1960) + gdc * idc[i]);
      ADC1_2_IRQHandler();
      done = true;
    }
  }
  if (adc_on) TIM1_UP_IRQHandler();
  for (int i = 0; i < 2; i++) runMotorPlant(i, powered && bridgeOn(i), (old[i][0] + TIMS[i]->CCR1) / 2.0,
                                            (old[i][1] + TIMS[i]->CCR2) / 2.0, (old[i][2] + TIMS[i]->CCR3) / 2.0);
  if (sim_iwdg.KR == 0xCCCC) dog = true;  // independent watchdog, 75 ms
  if (sim_iwdg.KR == 0xAAAA || !dog) { fed = t; sim_iwdg.KR = 0; }
  if (dog && t - fed > 0.075 && powered) { fprintf(stderr, "%.3f watchdog reset\n", t); powered = false; }
}
#endif

static void step() {
  static long n = 0;
  static double next_frame = 0;
  while (evi < evs.size() && evs[evi].t <= t) { set(evs[evi].k, evs[evi].v); evi++; }
  control();
  t += Ts; n++;
  if (t >= next_frame) { if (link) uartFrame(); next_frame += link_dt; }
  if (n % (long)dec == 0) {
    if (trace) fprintf(trace, "%.5f,%d,%d,%.1f,%.1f,%d,%d,%.2f,%.2f,%.2f,%.2f,%.2f,%.2f,%.2f,%d,%d,%d,%d,%d,%d,%.2f,%d\n", t, pwml, pwmr,
      M[0]->w * 30 / M_PI, M[1]->w * 30 / M_PI, rtY_Left.n_mot, rtY_Right.n_mot, pk[0], pk[1], M[0]->iq, M[0]->id,
      rtDW_Left.DataTypeConversion[0] / 16.0 / A2BIT_CONV, vpk, idc[0], enable, bridgeOn(0),
      rtY_Left.z_errCode, rtY_Right.z_errCode, rtDW_Left.z_ctrlMod, powered, rtDW_Left.Merge / 16.0, (int)sim_tim2.CCR3);
    pk[0] = pk[1] = vpk = 0;
  }
  if (t >= tend) { if (trace) fclose(trace); exit(0); }
}

extern "C" {
int sim_idle(void) { step(); return 1; }
__attribute__((weak)) void HAL_Delay(uint32_t ms) { for (uint32_t i = 0; i < ms * PWM_FREQ / 1000; i++) step(); }
uint32_t HAL_GetTick(void) { return (uint32_t)(t * 1000); }
GPIO_PinState HAL_GPIO_ReadPin(GPIO_TypeDef* p, uint16_t pin) {
  if (p == BUTTON_PORT && pin == BUTTON_PIN) return button ? GPIO_PIN_SET : GPIO_PIN_RESET;
  return GPIO_PIN_RESET;
}
void HAL_GPIO_WritePin(GPIO_TypeDef* p, uint16_t pin, GPIO_PinState s) {
  if (p != OFF_PORT || pin != OFF_PIN) return;
  powered = s == GPIO_PIN_SET;  // supply latch
  if (!powered) { fprintf(stderr, "%.3f power latch released\n", t); return; }
  // the latch is closed just after the controller is initialised: settings of config.h changed here
  for (P* q : {&rtP_Left, &rtP_Right}) {
    if (imax > 0) q->i_max = (int16_t)((int)(imax * A2BIT_CONV) << 4);
    if (nmax > 0) q->n_max = (int16_t)((int)nmax << 4);
    if (fw >= 0) { q->b_fieldWeakEna = fw > 0; q->id_fieldWeakMax = (int16_t)((int)(fw * A2BIT_CONV) << 4); }
    if (ctyp >= 0) q->z_ctrlTypSel = (uint8_t)ctyp;
    if (adv >= 0) q->a_phaAdvMax = (int16_t)((int)adv << 4);
    if (alo >= 0) q->n_fieldWeakAuthLo = (int16_t)((int)alo << 4);
    if (ahi >= 0) q->n_fieldWeakAuthHi = (int16_t)((int)ahi << 4);
    if (flo >= 0) q->r_fieldWeakLo = (int16_t)((int)flo << 4);
    if (fwhi > 0) q->r_fieldWeakHi = (int16_t)((int)fwhi << 4);
  }
  if (mode >= 0) ctrlModReqRaw = ctrlModReq = (uint8_t)mode;
}
void HAL_GPIO_TogglePin(GPIO_TypeDef*, uint16_t) {}
HAL_StatusTypeDef HAL_UART_Receive_DMA(UART_HandleTypeDef* h, uint8_t* b, uint16_t n) { h->hdmarx->buf = b; h->hdmarx->len = n; h->hdmarx->pos = 0; return HAL_OK; }
HAL_StatusTypeDef HAL_UART_Transmit_DMA(UART_HandleTypeDef*, uint8_t*, uint16_t) { return HAL_OK; }
HAL_StatusTypeDef HAL_UART_Transmit(UART_HandleTypeDef*, uint8_t*, uint16_t, uint32_t) { return HAL_OK; }
}

int main(int argc, char** argv) {
  // 6427 hoverboard motor (bench, 2026-12) with a light vehicle behind it, 10S battery
  PP.vbus = 39; PP.cbus = 0.5 * 470e-6; PP.rsup = 2 * 0.15; PP.isink = 500; PP.isrc = 0;
  PP.td = 0.75e-6; PP.tsw = 0.26e-6; PP.R = 0.155; PP.Ld = 0.358e-3; PP.Lq = 0.430e-3; PP.kv = 17.17;
  PP.J = 0.05; PP.B = 0.00273; PP.tc = 0.186; PP.noise = 0.06; PP.adc3 = true; PP.brake = false; PP.rds = 0.0108;
  std::vector<std::string> later;
  for (int i = 1; i < argc; i++) {
    std::string a = argv[i];
    double at = -1;
    if (a[0] == '@') { size_t s = a.find(' '); at = atof(a.substr(1, s - 1).c_str()); a = a.substr(s + 1); }
    const size_t e = a.find('=');
    const std::string k = a.substr(0, e), v = a.substr(e + 1);
    if (k == "trace") trace = fopen(v.c_str(), "w");
    else if (k == "dump") dumpf = fopen(v.c_str(), "wb");
    else if (at >= 0) evs.push_back({at, k, atof(v.c_str())});
    else set(k, atof(v.c_str()));
  }
  std::stable_sort(evs.begin(), evs.end(), [](const Ev& a, const Ev& b) { return a.t < b.t; });
  htim_left.Instance = &sim_tim8; htim_right.Instance = &sim_tim1;
#ifdef INTERLEAVED
  hadc1.Instance = &sim_adc1; hadc2.Instance = &sim_adc2; hadc3.Instance = &sim_adc3;
#endif
  for (int i = 0; i < 2; i++) { PlantParams q = PP; q.seed = 12345 + i; if (i) q.tl = -q.tl; M[i].reset(new Plant(q)); }
  if (trace) fprintf(trace, "t,pwml,pwmr,rpmL,rpmR,nL,nR,ipkL,ipkR,iq,id,iq_fw,vb,idc,enable,moe,errL,errR,ctrl,power,vq,pwm2\n");
  adc_buffer.batt1 = BAT_CALIB_ADC;
  eferu_main();
  return 0;
}
