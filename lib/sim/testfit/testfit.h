/* lib/sim/testfit/testfit.h: a number into a smaller type, for tests, fuzz programs and benches. A value that does not fit ends the
 * program there (rigor_require): the sanitizer run names the file and the line, the release run names the test.
 * The plain names take an unsigned value, the names with `signed` a signed one. Product code uses lib/base/core/narrow.h. */
#ifndef TESTFIT_H
#define TESTFIT_H

#include <stdint.h>

uint8_t testfit_u8(uint64_t value);
uint16_t testfit_u16(uint64_t value);
uint32_t testfit_u32(uint64_t value);
int32_t testfit_i32(uint64_t value);
uint8_t testfit_signed_u8(int64_t value);
uint16_t testfit_signed_u16(int64_t value);
uint32_t testfit_signed_u32(int64_t value);
int32_t testfit_signed_i32(int64_t value);

/* A letter, digit or sign of ASCII: 0 to 127. */
char testfit_ascii(int64_t value);

#endif
