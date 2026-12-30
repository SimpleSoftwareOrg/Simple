#ifndef APPS_CLUB_CLUBD_PLAN_CLUBD_PAGE_TRY_H
#define APPS_CLUB_CLUBD_PLAN_CLUBD_PAGE_TRY_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"
#include "lib/mod/screenbook/catalog/screenbook_book.h"

typedef struct clubd_try {
    screenbook_found found;
    uint32_t number;
    uint32_t stands;
    uint8_t kind;
    bool asked;
    bool known;
    bool given;
    bool was_kept;
    bool owner;
    uint8_t reserved[2];
} clubd_try;

void clubd_try_read(clubd_try *tried, const screenbook_book *book, const screenbook_asker *asker, core_str_t address);
__attribute__((warn_unused_result)) bool clubd_try_is(const clubd_try *tried, uint8_t kind, core_str_t name);
__attribute__((warn_unused_result)) bool clubd_try_text(const clubd_try *tried, uint8_t kind, core_str_t name, core_str_t *text);
__attribute__((warn_unused_result)) core_str_t clubd_try_over(const clubd_try *tried);
void clubd_try_put_address(core_buf_t *out, core_str_t address, uint32_t number, bool before);

#endif
