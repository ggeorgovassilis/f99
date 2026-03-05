#ifdef __VSCODE__
// Helper for VS Code IDE
// There is _no_ #ifndef VSCODEQUIRKS_H here because this header should be
// included last so that the #undefs below work

#undef __far
#define __far

#undef far
#define far

#undef __interrupt
#define __interrupt

#undef MK_FP
#define MK_FP(seg, off)                                                        \
    ((void *)((unsigned long)(seg) << 16 | (unsigned long)(off)))

#undef assert
#define assert(expression) ((void)0)

#undef int86
#define int86(p1, p2, p3) ((void)0);

#undef outp
#define outp(p1, p2) ((void)0);

#undef outpw
#define outpw(p1, p2) ((void)0);

#undef inp
#define inp(p1) (false)

#undef va_start
#define va_start(p1, p2) ((void)0);

#undef va_end
#define va_end(p1) ((void)0);

#undef int86x
#define int86x(p1, p2, p3, p4) ((void)0);

#undef __loadds
#define __loadds
#endif
