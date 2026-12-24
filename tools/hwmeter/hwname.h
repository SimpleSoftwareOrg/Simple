#ifndef TOOLS_HWMETER_HWNAME_H
#define TOOLS_HWMETER_HWNAME_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"

typedef enum hwname_kind { HWNAME_SECONDS = 0, HWNAME_MINUTES, HWNAME_KINDS } hwname_kind;

enum { HWNAME_LENGTH = 27 };

core_str_t hwname_prefix(hwname_kind kind);
bool hwname_write(core_buf_t *into, hwname_kind kind, int64_t at_ms);
bool hwname_read(core_str_t name, hwname_kind kind, int64_t *at_ms);

#endif
