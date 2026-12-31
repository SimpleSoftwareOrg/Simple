#ifndef LIB_FMT_WSFRAME_SRC_WSFRAME_RULES_H
#define LIB_FMT_WSFRAME_SRC_WSFRAME_RULES_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/fmt/wsframe/wsframe.h"

enum {
    WSFRAME_LENGTH_SINGLE_MAX = 125,
    WSFRAME_LENGTH_16_CODE = 126,
    WSFRAME_LENGTH_64_CODE = 127,
    WSFRAME_LENGTH_16_MAX = 65535,
    WSFRAME_LENGTH_64_MIN = 65536,
    WSFRAME_OP_CONT = 0,
    WSFRAME_OP_TEXT = 1,
    WSFRAME_OP_BINARY = 2,
    WSFRAME_OP_CLOSE = 8,
    WSFRAME_OP_PING = 9,
    WSFRAME_OP_PONG = 10,
    WSFRAME_FIN_BIT = 0x80,
    WSFRAME_RSV_MASK = 0x70,
    WSFRAME_OPCODE_MASK = 0x0F,
    WSFRAME_MASK_BIT = 0x80,
    WSFRAME_LEN_MASK = 0x7F
};

__attribute__((warn_unused_result)) bool wsframe_utf8_valid(const uint8_t *bytes, size_t len);
__attribute__((warn_unused_result)) bool wsframe_close_code_valid(uint16_t code);
__attribute__((warn_unused_result)) bool wsframe_bytes_valid(wsframe_bytes bytes);
__attribute__((warn_unused_result)) uint64_t wsframe_length_max(void);
void wsframe_put_be16(uint8_t *out, uint16_t value);
void wsframe_put_be64(uint8_t *out, uint64_t value);

#endif
