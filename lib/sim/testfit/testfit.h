/* lib/sim/testfit/testfit.h: a number into a smaller type, for tests, fuzz programs and benches. A value that does not fit ends the
 * program there (rigor_require): the sanitizer run names the file and the line, the release run names the test.
 * The plain names take an unsigned value, the names with `signed` a signed one. Product code uses lib/base/core/narrow.h. */
#ifndef TESTFIT_H
#define TESTFIT_H

#include <stdbool.h>
#include <stdint.h>

void testfit_sure(bool held);

__attribute__((warn_unused_result)) uint8_t testfit_u8(uint64_t value);
__attribute__((warn_unused_result)) uint16_t testfit_u16(uint64_t value);
__attribute__((warn_unused_result)) uint32_t testfit_u32(uint64_t value);
__attribute__((warn_unused_result)) int32_t testfit_i32(uint64_t value);
__attribute__((warn_unused_result)) uint8_t testfit_signed_u8(int64_t value);
__attribute__((warn_unused_result)) uint16_t testfit_signed_u16(int64_t value);
__attribute__((warn_unused_result)) int16_t testfit_signed_i16(int64_t value);
__attribute__((warn_unused_result)) uint32_t testfit_signed_u32(int64_t value);
__attribute__((warn_unused_result)) int32_t testfit_signed_i32(int64_t value);

/* The low 8, 16 or 32 bits, the rest dropped on purpose: for a model of a counter that wraps around. */
__attribute__((warn_unused_result)) uint8_t testfit_low_u8(int64_t value);
__attribute__((warn_unused_result)) uint16_t testfit_low_u16(int64_t value);
__attribute__((warn_unused_result)) uint32_t testfit_low_u32(int64_t value);
__attribute__((warn_unused_result)) int32_t testfit_low_i32(int64_t value);

/* A letter, digit or sign of ASCII: 0 to 127. */
__attribute__((warn_unused_result)) char testfit_ascii(int64_t value);

#endif
