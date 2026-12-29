/* test.h - the checks of the portable tests (tests/portable, docs/PORTING.md
 * phase 7): no game data, no SDL window; each test prints one summary line
 * and exits with 0 when every check passed. */
#ifndef POD_TEST_H
#define POD_TEST_H

#include <stdio.h>

static int test_checks, test_failures;

static inline void test_fail(const char *file, int line, const char *what,
                      unsigned long long got, unsigned long long want)
{
    test_failures++;
    if (test_failures <= 40)
        fprintf(stderr, "%s:%d: FAILED %s (got 0x%llx, expected 0x%llx)\n",
                file, line, what, got, want);
}

#define CHECK(cond) do { test_checks++; \
        if (!(cond)) test_fail(__FILE__, __LINE__, #cond, 0, 1); } while (0)
#define CHECK_EQ(got, want) do { \
        unsigned long long g_ = (unsigned long long)(got), w_ = (unsigned long long)(want); \
        test_checks++; \
        if (g_ != w_) test_fail(__FILE__, __LINE__, #got " == " #want, g_, w_); } while (0)

/* the summary line; the exit code of main */
static inline int test_done(const char *name)
{
    printf("%s: %d checks, %d failed%s\n", name, test_checks, test_failures,
           test_failures ? "" : ": ok");
    fflush(stdout);
    return test_failures != 0;
}

/* a small deterministic generator (xorshift32): the same data everywhere */
static unsigned test_rng_state = 0x12345678u;

static inline unsigned test_rand(void)
{
    unsigned x = test_rng_state;

    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    return test_rng_state = x & 0xffffffffu;
}

#endif
