// Serial port of the simulated STM32: part of mcu.cpp, which includes it once.
//
//   USART2, one byte at a time: speed from its divider and its clock, data register + shift register in both directions, flags, overrun,
//   interrupt. The bytes that come in are given by the sketch (simUartIn), those that go out are given to it (sim_uart_out).
// Not simulated: the levels of the pins, the other USARTs, DMA, FIFO, parity, a wrong speed at the other end.

void (*sim_uart_out)(uint8_t c, double t) = nullptr;
#if defined(USART_ISR_RXNE) || defined(USART_ISR_RXNE_RXFNE)
#define UART_NEW  // F7, G4, H7, L4: ISR, ICR, RDR, TDR
#define UART_SR ISR
#define UART_DIN RDR
#define UART_DOUT TDR
#else
#define UART_SR SR
#define UART_DIN DR
#define UART_DOUT DR
#endif
// the same bits in SR and ISR, and in CR1
static const uint32_t U_ORE = 1 << 3, U_RXNE = 1 << 5, U_TC = 1 << 6, U_TXE = 1 << 7;
static struct UartState {
  bool sending = false, full = false;  // a byte in the shift register; one waits in the data register
  uint8_t shift = 0, next = 0;
  int64_t end = 0;
  std::multimap<int64_t, uint8_t> in;
} g_uart;
static bool isUart(uintptr_t p) { return p >= USART2_BASE && p < USART2_BASE + sizeof(USART_TypeDef); }
static bool uartClock() {
#ifdef STM32H7xx
  return raw(RCC->APB1LENR) >> 17 & 1;
#elif defined(STM32G0xx)
  return raw(RCC->APBENR1) >> 17 & 1;
#elif defined(ADC_OLD) || defined(STM32F0xx) || defined(STM32F3xx)
  return raw(RCC->APB1ENR) >> 17 & 1;
#else
  return raw(RCC->APB1ENR1) >> 17 & 1;
#endif
}
double simUartBaud() {
  Model m;
#ifdef UART_NEW
  if (__HAL_RCC_GET_USART2_SOURCE() != 0) unsupported("clock of the USART other than PCLK1");
  if (raw(USART2->CR1) & USART_CR1_OVER8) unsupported("USART with 8 samples per bit");
#endif
  const uint32_t div = raw(USART2->BRR) & 0xffff;
  return div ? (double)HAL_RCC_GetPCLK1Freq() / div : 0;
}
static double uartBits() {
  const uint32_t c = raw(USART2->CR1);
#ifdef USART_CR1_M1
  if (c & USART_CR1_M1) unsupported("USART with 7 bits");
#endif
#ifdef UART_NEW
  const bool nine = c & USART_CR1_M0;
#else
  const bool nine = c & USART_CR1_M;
#endif
  return (nine ? 11 : 10) + (raw(USART2->CR2) & USART_CR2_STOP_1 ? 1 : 0);
}
static bool uartOn(uint32_t bit) { const uint32_t c = raw(USART2->CR1); return uartClock() && (c & USART_CR1_UE) && (c & bit); }
static void uartSend(uint8_t v, int64_t now) {
  const double baud = simUartBaud();
  if (baud <= 0) { unsupported("USART without a speed"); return; }
  g_uart.sending = true;
  g_uart.shift = v;
  g_uart.end = now + llround(uartBits() / baud * 2 * g_fsys);
}
static int64_t uartNext() { return std::min(g_uart.sending ? g_uart.end : INT64_MAX, g_uart.in.empty() ? INT64_MAX : g_uart.in.begin()->first); }
static void uartEvent(int64_t now) {
  uint32_t& sr = raw(USART2->UART_SR);
  if (g_uart.sending && g_uart.end <= now) {
    g_uart.sending = false;
    if (sim_uart_out) sim_uart_out(g_uart.shift, toS(now));
    if (g_uart.full) { g_uart.full = false; sr |= U_TXE; uartSend(g_uart.next, now); }
    else sr |= U_TC;
    return;
  }
  const uint8_t c = g_uart.in.begin()->second;
  g_uart.in.erase(g_uart.in.begin());
  if (!uartOn(USART_CR1_RE)) return;
  if (sr & U_RXNE) { sr |= U_ORE; return; }  // the byte before has not been read: this one is lost
  raw(USART2->UART_DIN) = c;
  sr |= U_RXNE;
}
void simUartIn(uint8_t c, double t) { g_uart.in.emplace(toH(t), c); g_next = -1; }
static void uartReset() {
  g_uart.sending = g_uart.full = false;
  for (uintptr_t a = USART2_BASE; a < USART2_BASE + sizeof(USART_TypeDef); a += 4) at(a) = 0;
  raw(USART2->UART_SR) = U_TC | U_TXE;
}
static uint32_t uartRead(uintptr_t p) {
  if (!uartClock()) return 0;
  if (p == (uintptr_t)&USART2->UART_DIN) {
    const uint32_t v = at(p);
    raw(USART2->UART_SR) &= ~U_RXNE;
#ifndef UART_NEW
    raw(USART2->UART_SR) &= ~U_ORE;  // read after SR
#endif
    return v;
  }
  return at(p);
}
static void uartWrite(uintptr_t p, uint32_t v, int64_t now) {
  if (!uartClock()) { simEvent("mcu_no_clock", 2, "write to a USART whose clock is off: lost"); return; }
  uint32_t& sr = raw(USART2->UART_SR);
  if (p == (uintptr_t)&USART2->UART_DOUT) {
    if (!uartOn(USART_CR1_TE)) return;
    sr &= ~U_TC;
    if (!g_uart.sending) uartSend(v, now);
    else { g_uart.next = v; g_uart.full = true; sr &= ~U_TXE; }
    return;
  }
#ifdef UART_NEW
  if (p == (uintptr_t)&USART2->ISR) return;
  if (p == (uintptr_t)&USART2->ICR) { sr &= ~(v & 0xffffff5fu); return; }
  if (p == (uintptr_t)&USART2->RQR) { if (v & USART_RQR_RXFRQ) sr &= ~U_RXNE; return; }
  if (p == (uintptr_t)&USART2->RDR) return;
#else
  if (p == (uintptr_t)&USART2->SR) { sr &= v | ~(U_RXNE | U_TC); return; }
#endif
#ifdef USART_CR1_FIFOEN
  if (p == (uintptr_t)&USART2->CR1 && (v & USART_CR1_FIFOEN)) unsupported("FIFO of the USART");
#endif
  if (p == (uintptr_t)&USART2->CR3 && (v & (USART_CR3_DMAR | USART_CR3_DMAT))) unsupported("DMA of the USART");
  at(p) = v;
#ifdef UART_NEW
  if (p == (uintptr_t)&USART2->CR1) {
    sr = uartOn(USART_CR1_TE) ? sr | USART_ISR_TEACK : sr & ~USART_ISR_TEACK;
#ifdef USART_ISR_REACK
    sr = uartOn(USART_CR1_RE) ? sr | USART_ISR_REACK : sr & ~USART_ISR_REACK;
#endif
  }
#endif
}
static bool uartLevel() {
  const uint32_t s = raw(USART2->UART_SR), c = raw(USART2->CR1);
  return (s & c & (U_RXNE | U_TC | U_TXE)) || ((c & U_RXNE) && (s & U_ORE))
#ifdef UART_NEW
      || ((raw(USART2->CR3) & USART_CR3_EIE) && (s & U_ORE))
#endif
      ;
}
extern "C" void USART2_IRQHandler(void);
#include "clock.h"
void enableClock(sourceClock_t) { unsupported("clock of the low-power serial port"); }
