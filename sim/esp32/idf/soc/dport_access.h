// In place of the one of Espressif, made of assembly code for its two processors.
#pragma once
#include "soc/soc.h"
#define DPORT_REG_READ(r) simRegRead(r)
#define DPORT_REG_WRITE(r, v) simRegWrite((r), (v))
#define DPORT_READ_PERI_REG(r) simRegRead(r)
#define DPORT_WRITE_PERI_REG(r, v) simRegWrite((r), (v))
#define DPORT_REG_SET_BIT(r, b) simRegWrite((r), simRegRead(r) | (b))
#define DPORT_REG_CLR_BIT(r, b) simRegWrite((r), simRegRead(r) & ~(b))
#define DPORT_SET_PERI_REG_MASK(r, b) DPORT_REG_SET_BIT(r, b)
#define DPORT_CLEAR_PERI_REG_MASK(r, b) DPORT_REG_CLR_BIT(r, b)
