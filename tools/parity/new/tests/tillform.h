#ifndef TOOLS_PARITY_NEW_TESTS_TILLFORM_H
#define TOOLS_PARITY_NEW_TESTS_TILLFORM_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"

enum { TILLFORM_TIME_BYTES = 19 };

void tillform_put_time(core_buf_t *out, int64_t utc);
bool tillform_value(core_str_t form, const char *name, char *out, size_t room);
uint32_t tillform_number(const char *text);
int64_t tillform_utc(const char *text);
int64_t tillform_wall(const char *text);
int64_t tillform_wall_of(int64_t utc);

#endif
