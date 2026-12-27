/* The recompiled game's x87 maths, the same on every PC: force-included into the generated code (cmake/core_math.cmake),
 * so sin(), cos() and the rest there are CORE-MATH's correctly rounded ones (third_party/core-math), not the C library's.
 * Square root, fmod, remquo, ldexp and the like are exact everywhere already. */
#ifndef HITZ_EXACT_MATH_H
#define HITZ_EXACT_MATH_H
#include <math.h>
double cr_sin(double);
double cr_cos(double);
double cr_tan(double);
double cr_atan2(double, double);
double cr_log2(double);
double cr_exp2(double);
/* F2XM1 is generated as expm1(x * ln 2). exp2 - 1 is exact for its operands (-1 to 1), and the game's pow() adds the 1
 * straight back, so nothing is lost for small ones. */
static inline double hitz_f2xm1_ln2(double v) { return cr_exp2(v / 0.69314718055994530942) - 1.0; }
#define sin(x) cr_sin(x)
#define cos(x) cr_cos(x)
#define tan(x) cr_tan(x)
#define atan2(y, x) cr_atan2(y, x)
#define log2(x) cr_log2(x)
#define expm1(v) hitz_f2xm1_ln2(v)
#endif
