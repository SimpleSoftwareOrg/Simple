/* lib/base/core/hex.h: bytes as text. Two digits of 0-9 and a-f for each byte, its high half first.
   `out` has room for twice `count` signs; no NUL is written behind them. */
#ifndef CORE_HEX_H
#define CORE_HEX_H

#include <stdbool.h>
#include <stddef.h>

#include "lib/base/core/str.h"

enum { CORE_HEX_SIGNS_OF_BYTE = 2 };

void core_hex_write(char *out, const unsigned char *bytes, size_t count);

/* The way back, for `text` of exactly twice `count` digits of 0-9 and a-f: capital letters are refused. When it is false, `out` may
   hold the bytes before the bad digit. */
__attribute__((warn_unused_result)) bool core_hex_read(unsigned char *out, core_str_t text, size_t count);

#endif
