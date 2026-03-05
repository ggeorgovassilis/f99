#ifndef VSCODE_COMPAT_ASSERT_H
#define VSCODE_COMPAT_ASSERT_H

// IDE-only shadow of <assert.h>.
// Prevents IntelliSense from flagging assert() calls with:
//   "argument of type const char* is incompatible with parameter of type char*"
// The Watcom assert.h declares its helpers with non-const char*, but
// the string literals passed by the assert macro (#expr, __FILE__, __func__)
// are const char*. This shadow is found first by IntelliSense (via includePath
// ordering in c_cpp_properties.json) but is never on the Watcom compiler's
// include path, so the real build is unaffected.

#ifdef __VSCODE__
#undef assert
#define assert(expression) ((void)0)
#endif

#endif
