#ifndef SYSTEMS_NOTICES_FORYOU_FROM_ACCOUNTS_TESTS_FROM_ACCOUNTS_KIT_H
#define SYSTEMS_NOTICES_FORYOU_FROM_ACCOUNTS_TESTS_FROM_ACCOUNTS_KIT_H

#include <stdbool.h>

#include "lib/mod/notice/catalog/notice_book.h"
#include "systems/notices/foryou/from_accounts/from_accounts.h"

enum {
    FROM_ACCOUNTS_KIT_SOURCE = 90311,
    FROM_ACCOUNTS_KIT_SYSTEM = 8,
    FROM_ACCOUNTS_KIT_ACCOUNT = 2,
    FROM_ACCOUNTS_KIT_OWNER = 7,
    FROM_ACCOUNTS_KIT_TIME = 1900190800,
    FROM_ACCOUNTS_KIT_LATER = 1900200000
};

from_accounts_fact from_accounts_kit_fact(from_accounts_state state);
bool from_accounts_kit_read_raise(const from_accounts_out *out, notice_raise *raise, notice_texts *texts);
bool from_accounts_kit_read_over(const from_accounts_out *out, notice_over *over);
bool from_accounts_kit_text_is(ev_bytes text, const char *want);

#endif
