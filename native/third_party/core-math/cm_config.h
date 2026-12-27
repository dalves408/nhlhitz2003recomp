/* Force-included into every CORE-MATH file. x86-64 builds must run on CPUs without FMA, where clang would turn
 * __builtin_fma into the C runtime's fma: use det_fma.c, which is exact on every CPU. ARM64 always has FMA. */
#ifndef HITZ_CM_CONFIG_H
#define HITZ_CM_CONFIG_H
#if defined(__x86_64__) && !defined(__FMA__)
double hitz_fma(double a, double b, double c);
#define __builtin_fma hitz_fma
#endif
#endif
