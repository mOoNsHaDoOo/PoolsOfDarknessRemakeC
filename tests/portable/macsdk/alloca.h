/* stand-in (tests/portable/macsdk/README) */
#ifndef STANDIN_ALLOCA_H
#define STANDIN_ALLOCA_H
#include <stddef.h>
#define alloca(n) __builtin_alloca(n)
#endif
