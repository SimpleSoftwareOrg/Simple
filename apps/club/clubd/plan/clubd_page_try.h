#ifndef APPS_CLUB_CLUBD_PLAN_CLUBD_PAGE_TRY_H
#define APPS_CLUB_CLUBD_PLAN_CLUBD_PAGE_TRY_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/mod/screenbook/catalog/screenbook_book.h"
#include "lib/view/blockpage/blockpage.h"
#include "lib/view/pageaddress/pageaddress.h"
#include "lib/view/screenfile/screenfile.h"

enum { CLUBD_TRY_WORDS_BYTES = 256 };

typedef struct clubd_try {
    screenbook_found found;
    uint32_t number;
    uint32_t stands;
    uint8_t kind;
    bool asked;
    bool given;
    bool owner;
    uint8_t reserved[4];
} clubd_try;

typedef struct clubd_try_note {
    char words[CLUBD_TRY_WORDS_BYTES];
    char action[BLOCKPAGE_ACTION_BYTES];
} clubd_try_note;

void clubd_try_read(clubd_try *tried, const screenbook_book *book, const screenbook_asker *asker, core_str_t address);
__attribute__((warn_unused_result)) bool clubd_try_is(const clubd_try *tried, uint8_t kind, core_str_t name);
__attribute__((warn_unused_result)) bool clubd_try_text(const clubd_try *tried, uint8_t kind, core_str_t name, core_str_t *text);
__attribute__((warn_unused_result)) bool clubd_try_note_of(const clubd_try *tried, clubd_try_note *room, blockpage_note *note);

#endif
