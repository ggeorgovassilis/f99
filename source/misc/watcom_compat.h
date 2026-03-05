#ifndef F99_WATCOM_COMPAT_H
#define F99_WATCOM_COMPAT_H

#include "vscodequirks.h"
#include <stdarg.h>
#include <stdio.h>

#if defined(__WATCOMC__)
extern "C" void __far *_fmemset(void __far *ptr, int value, size_t count);
#endif

#if defined(__WATCOMC__)
extern "C" int _vsnprintf(char *buffer, size_t count, const char *format, va_list argptr);
#define F99_VSNPRINTF _vsnprintf
#else
#define F99_VSNPRINTF vsnprintf
#endif

#endif // F99_WATCOM_COMPAT_H