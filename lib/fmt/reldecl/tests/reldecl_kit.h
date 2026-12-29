#ifndef LIB_FMT_RELDECL_TESTS_RELDECL_KIT_H
#define LIB_FMT_RELDECL_TESTS_RELDECL_KIT_H

#include "lib/fmt/reldecl/reldecl.h"

enum { RELDECL_KIT_ROOM = 4 * RELDECL_BYTES };

#define RELDECL_FIRST_ROWS                                                                   \
    "reldecl 1\nchange fee.charged fee where country=250 from +0.40% to +0.55% of price\n" \
    "change fee.charged text any\nnew fee.waived\nunread fee.waived\ntime 4x\n"
#define RELDECL_LAST_ROWS "place orders.list\nsays Search orders by place\nfigure payment.failed share worse up alarm 2%\nend\n"
#define RELDECL_EXAMPLE RELDECL_FIRST_ROWS RELDECL_LAST_ROWS
#define RELDECL_FULL RELDECL_FIRST_ROWS "person no the total is shared by all\n" RELDECL_LAST_ROWS

typedef struct reldecl_kit_text {
    char room[RELDECL_KIT_ROOM];
    core_buf_t buf;
} reldecl_kit_text;

void reldecl_kit_start(reldecl_kit_text *into);
void reldecl_kit_put(reldecl_kit_text *into, const char *text);
void reldecl_kit_repeat(reldecl_kit_text *into, char sign, uint32_t count);
void reldecl_kit_numbered(reldecl_kit_text *into, const char *before, const char *behind, uint32_t count);
__attribute__((warn_unused_result)) core_str_t reldecl_kit_rows(reldecl_kit_text *into, const char *rows);
__attribute__((warn_unused_result)) core_str_t reldecl_kit_swapped(reldecl_kit_text *into, const char *text, const char *old, const char *new);
__attribute__((warn_unused_result)) bool reldecl_kit_is(const reldecl_refusal *why, reldecl_reason reason, uint32_t line, const char *word);

#endif
