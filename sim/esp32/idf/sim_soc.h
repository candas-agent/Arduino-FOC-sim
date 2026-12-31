// Added by suite/esp32core.py at the end of soc/soc.h: a register reached by its address is one of the simulated microcontroller.
#pragma once
#include <stdint.h>
#ifdef __cplusplus
extern "C" {
#endif
uint32_t simRegRead(uint32_t address);
void simRegWrite(uint32_t address, uint32_t value);
#ifdef __cplusplus
}
#endif
#undef REG_WRITE
#undef REG_READ
#undef REG_GET_BIT
#undef REG_SET_BIT
#undef REG_CLR_BIT
#undef REG_SET_BITS
#undef READ_PERI_REG
#undef WRITE_PERI_REG
#undef CLEAR_PERI_REG_MASK
#undef SET_PERI_REG_MASK
#define REG_WRITE(r, v) simRegWrite((r), (v))
#define REG_READ(r) simRegRead(r)
#define REG_GET_BIT(r, b) (simRegRead(r) & (b))
#define REG_SET_BIT(r, b) simRegWrite((r), simRegRead(r) | (b))
#define REG_CLR_BIT(r, b) simRegWrite((r), simRegRead(r) & ~(b))
#define REG_SET_BITS(r, b, m) simRegWrite((r), (simRegRead(r) & ~(m)) | ((b) & (m)))
#define READ_PERI_REG(r) simRegRead(r)
#define WRITE_PERI_REG(r, v) simRegWrite((r), (uint32_t)(v))
#define CLEAR_PERI_REG_MASK(r, m) simRegWrite((r), simRegRead(r) & ~(m))
#define SET_PERI_REG_MASK(r, m) simRegWrite((r), simRegRead(r) | (m))
