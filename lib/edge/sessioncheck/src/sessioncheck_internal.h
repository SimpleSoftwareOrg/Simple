#ifndef LIB_EDGE_SESSIONCHECK_SRC_SESSIONCHECK_INTERNAL_H
#define LIB_EDGE_SESSIONCHECK_SRC_SESSIONCHECK_INTERNAL_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/str.h"

enum { SESSIONCHECK_TOKEN_BYTES = 32 };

core_str_t sessioncheck_cookie_name(void);

bool sessioncheck_door_cookie(core_str_t pair, core_str_t *rest);

bool sessioncheck_token(core_str_t line, uint8_t token[SESSIONCHECK_TOKEN_BYTES]);

void sessioncheck_clear(volatile unsigned char *bytes, size_t len);

#endif
