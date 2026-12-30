/* lib/base/core/hex.h: bytes as text. Two digits of 0-9 and a-f for each byte, its high half first.
   `out` has room for twice `count` signs; no NUL is written behind them. Back again: core_parse_hex_nibble. */
#ifndef CORE_HEX_H
#define CORE_HEX_H

#include <stddef.h>

void core_hex_write(char *out, const unsigned char *bytes, size_t count);

#endif
