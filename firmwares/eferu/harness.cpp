// Runs the EFeru hoverboard firmware (its own main(), control interrupt and generated controller, unmodified) on two
// simulated hub motors. Usage: eferu key=value ... "@time key=value" ... ; keys: see set().
// The control interrupt runs once per PWM period, as on the board: the phase currents sampled at the start of a period
// give the duty cycles of the next one.
#include <cmath>
#include <cstdio>
#include <cstdlib>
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
int eferu_main(void);
void DMA1_Channel1_IRQHandler(void);
GPIO_TypeDef sim_gpioa, sim_gpiob, sim_gpioc;
TIM_TypeDef sim_tim1, sim_tim8;
DMA_TypeDef sim_dma1;
volatile adc_buf_t adc_buffer;
TIM_HandleTypeDef htim_left, htim_right;
ADC_HandleTypeDef hadc1, hadc2;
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
extern DW rtDW_Left, rtDW_Right;
// not simulated: peripheral set-up, flash
void MX_GPIO_Init(void) {}
void MX_TIM_Init(void) {}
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

static void set(const std::string& k, double v) {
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
  else if (k == "single") single = v;
  else if (k == "ga") ga = v; else if (k == "gb") gb = v; else if (k == "gdc") gdc = v;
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

static void uartFrame() {
  if (!huart2.hdmarx->buf) return;
  SerialCommand c;
  c.start = SERIAL_START_FRAME; c.steer = (int16_t)cmd_steer; c.speed = (int16_t)cmd_speed;
  c.checksum = (uint16_t)(c.start ^ c.steer ^ c.speed);
  DMA_HandleTypeDef* d = huart2.hdmarx;
  for (unsigned k = 0; k < sizeof c; k++) { if (d->pos >= d->len) d->pos = 0; d->buf[d->pos++] = ((uint8_t*)&c)[k]; }
  usart2_rx_check();
}

static void step() {
  static long n = 0;
  static double next_frame = 0, pk[2] = {0, 0}, vpk = 0;
  while (evi < evs.size() && evs[evi].t <= t) { set(evs[evi].k, evs[evi].v); evi++; }
  const TIM_TypeDef* tim[2] = {&sim_tim8, &sim_tim1};
  static const double res = 64000000 / 2 / PWM_FREQ;
  for (int i = 0; i < 2; i++) {
    Plant& m = *M[i];
    m.setDuty(tim[i]->CCR1 / res, tim[i]->CCR2 / res, tim[i]->CCR3 / res);
    const bool on = powered && (tim[i]->BDTR & TIM_BDTR_MOE);
    m.setPhaseEnable(on ? 7 & ~(i == 0 ? (int)open_phase : 0) : 0);
    if (!(i == 1 && single)) m.advance(Ts);
    double a, b, c;
    m.phaseCurrents(a, b, c);
    pk[i] = std::max({pk[i], std::fabs(a), std::fabs(b), std::fabs(c)});
    idc[i] += ((m.isup_acc - isup_prev[i]) / Ts - idc[i]) * (1 - std::exp(-Ts / taudc));
    isup_prev[i] = m.isup_acc;
    vpk = std::max(vpk, m.vb);
  }
  auto ph = [&](int i, int x) {  // both MOSFETs off: the node sits at a rail, the amplifier saturates
    Plant& m = *M[i];
    double c[3]; m.phaseCurrents(c[0], c[1], c[2]);
    if (!m.phaseEnabled(x)) return std::fabs(c[x]) < 0.05 ? 0.0 : c[x] > 0 ? 1e3 : -1e3;
    return x == 0 ? m.adc_a : x == 1 ? m.adc_b : m.adc_c;
  };
  adc_buffer.rlA = adc(2016 - ga * ph(0, 0)); adc_buffer.rlB = adc(2010 - gb * ph(0, 1));
  adc_buffer.rrB = adc(2021 - ga * ph(1, 1)); adc_buffer.rrC = adc(2008 - gb * ph(1, 2));
  adc_buffer.dcl = adc(1960 + gdc * idc[0]); adc_buffer.dcr = adc(1955 + gdc * idc[1]);
  adc_buffer.batt1 = adc((M[0]->vb + M[1]->vb) / 2 * 100 * BAT_CALIB_ADC / BAT_CALIB_REAL_VOLTAGE);
  adc_buffer.temp = TEMP_CAL_LOW_ADC;
  int h[2] = {hallIn(0), hallIn(1)};
  h[0] = (h[0] & ~(int)hall_stuck) | ((int)hall_level & (int)hall_stuck);
  if (glitch > 0) { h[0] ^= 4; glitch--; }
  sim_gpiob.IDR = (h[0] & 4 ? 0 : LEFT_HALL_U_PIN) | (h[0] & 2 ? 0 : LEFT_HALL_V_PIN) | (h[0] & 1 ? 0 : LEFT_HALL_W_PIN);
  sim_gpioc.IDR = (h[1] & 4 ? 0 : RIGHT_HALL_U_PIN) | (h[1] & 2 ? 0 : RIGHT_HALL_V_PIN) | (h[1] & 1 ? 0 : RIGHT_HALL_W_PIN);
  if (powered && adc_on) DMA1_Channel1_IRQHandler();
  t += Ts; n++;
  if (t >= next_frame) { if (link) uartFrame(); next_frame += link_dt; }
  if (n % (long)dec == 0) {
    if (trace) fprintf(trace, "%.5f,%d,%d,%.1f,%.1f,%d,%d,%.2f,%.2f,%.2f,%.2f,%.2f,%.2f,%.2f,%d,%d,%d,%d,%d,%d,%.2f\n", t, pwml, pwmr,
      M[0]->w * 30 / M_PI, M[1]->w * 30 / M_PI, rtY_Left.n_mot, rtY_Right.n_mot, pk[0], pk[1], M[0]->iq, M[0]->id,
      rtDW_Left.DataTypeConversion[0] / 16.0 / A2BIT_CONV, vpk, idc[0], enable, (tim[0]->BDTR & TIM_BDTR_MOE) != 0,
      rtY_Left.z_errCode, rtY_Right.z_errCode, rtDW_Left.z_ctrlMod, powered, rtDW_Left.Merge / 16.0);
    pk[0] = pk[1] = vpk = 0;
  }
  if (t >= tend) { if (trace) fclose(trace); exit(0); }
}

extern "C" {
int sim_idle(void) { step(); return 1; }
void HAL_Delay(uint32_t ms) { for (uint32_t i = 0; i < ms * PWM_FREQ / 1000; i++) step(); }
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
    else if (at >= 0) evs.push_back({at, k, atof(v.c_str())});
    else set(k, atof(v.c_str()));
  }
  std::stable_sort(evs.begin(), evs.end(), [](const Ev& a, const Ev& b) { return a.t < b.t; });
  for (int i = 0; i < 2; i++) { PlantParams q = PP; q.seed = 12345 + i; if (i) q.tl = -q.tl; M[i].reset(new Plant(q)); }
  if (trace) fprintf(trace, "t,pwml,pwmr,rpmL,rpmR,nL,nR,ipkL,ipkR,iq,id,iq_fw,vb,idc,enable,moe,errL,errR,ctrl,power,vq\n");
  adc_buffer.batt1 = BAT_CALIB_ADC;
  eferu_main();
  return 0;
}
