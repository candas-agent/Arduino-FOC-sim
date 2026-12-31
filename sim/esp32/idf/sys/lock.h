#pragma once
#include <stddef.h>
typedef int _lock_t;
#define _lock_acquire(l) ((void)(l))
#define _lock_release(l) ((void)(l))
// from sys/cdefs.h of the C library of Espressif
#ifndef __containerof
#define __containerof(x, s, m) ((s*)((char*)(x) - offsetof(s, m)))
#endif
