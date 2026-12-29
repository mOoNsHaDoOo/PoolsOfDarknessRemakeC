/* stand-in (tests/portable/macsdk/README) */
#ifndef STANDIN_MATH_H
#define STANDIN_MATH_H
#include <sys/cdefs.h>
__BEGIN_DECLS
#define M_PI       3.14159265358979323846
#define M_SQRT1_2  0.70710678118654752440
#define M_SQRT2    1.41421356237309504880
#define HUGE_VAL   __builtin_huge_val()
#define INFINITY   __builtin_inff()
#define NAN        __builtin_nanf("")
double sin(double); double cos(double); double tan(double); double atan(double);
double atan2(double, double); double asin(double); double acos(double);
double exp(double); double log(double); double log10(double); double pow(double, double);
double sqrt(double); double fabs(double); double floor(double); double ceil(double);
double fmod(double, double); double round(double); double trunc(double); double copysign(double, double);
float sinf(float); float cosf(float); float sqrtf(float); float fabsf(float); float floorf(float);
float ceilf(float); float powf(float, float); float roundf(float); float truncf(float);
float expf(float); float logf(float); float log10f(float); float fmodf(float, float);
float atanf(float); float atan2f(float, float); float acosf(float); float asinf(float);
float tanf(float); float copysignf(float, float); float scalbnf(float, int);
double scalbn(double, int); double ldexp(double, int); double frexp(double, int *);
long lrint(double); long lround(double); double rint(double);
__END_DECLS
#endif
