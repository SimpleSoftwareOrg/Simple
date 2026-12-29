#ifndef LIB_VIEW_ROWS_TESTS_KIT_H
#define LIB_VIEW_ROWS_TESTS_KIT_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/view/rows/rows.h"

enum { KIT_GUARD_BYTES = 64, KIT_GUARD = 0xA5 };

typedef struct kit_answer {
    call_reply fixed;
    uint32_t prepared;
    bool agreed;
    bool guards_kept;
    rows_render_rc rendered;
    const char *text;
} kit_answer;

extern const uint64_t kit_conn;

__attribute__((warn_unused_result)) const kit_answer *kit_reply(rows_fill_fn fill, const void *subject, uint8_t is_error);
__attribute__((warn_unused_result)) const char *kit_text_of(rows_fill_fn fill, const void *subject);
__attribute__((warn_unused_result)) const unsigned char *kit_tail(void);
__attribute__((warn_unused_result)) rows_render_rc kit_render(const unsigned char *tail, uint32_t bytes);
__attribute__((warn_unused_result)) const char *kit_rendered(void);
__attribute__((warn_unused_result)) size_t kit_rendered_length(void);
__attribute__((warn_unused_result)) char *rows_kit_repeat(char byte, size_t count);

#endif
