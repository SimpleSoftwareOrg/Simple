#ifndef LIB_VIEW_SCREENFRAME_SCREENFRAME_PUT_H
#define LIB_VIEW_SCREENFRAME_SCREENFRAME_PUT_H

#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"

void frame_put(core_buf_t *out, const char *pattern, core_str_t name);
void frame_answers(core_buf_t *out);
void frame_put_string(core_buf_t *out, core_str_t text);

#endif
