#ifndef F99_ASSERTS_H
#define F99_ASSERTS_H

#include <assert.h>
#include "vscodequirks.h"
// Small helpers to make bounds/parameter asserts readable.
// These compile out when NDEBUG is defined (standard assert behavior).

#ifdef __VSCODE__
#define ASSERT_NOT_NULL(p) ((void)0)
#define ASSERT_POSITIVE(v) ((void)0)
#define ASSERT_NONNEGATIVE(v) ((void)0)
#define ASSERT_INDEX(i, n) ((void)0)
#define ASSERT_RANGE_INCLUSIVE(v, lo, hi) ((void)0)
#else
#define ASSERT_NOT_NULL(p) assert((p) != 0)
#define ASSERT_POSITIVE(v) assert((v) > 0)
#define ASSERT_NONNEGATIVE(v) assert((v) >= 0)
#define ASSERT_INDEX(i, n) assert((i) >= 0 && (i) < (n))
#define ASSERT_RANGE_INCLUSIVE(v, lo, hi) assert((v) >= (lo) && (v) <= (hi))
#endif

#endif
