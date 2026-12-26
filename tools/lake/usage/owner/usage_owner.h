#ifndef TOOLS_LAKE_USAGE_OWNER_USAGE_OWNER_H
#define TOOLS_LAKE_USAGE_OWNER_USAGE_OWNER_H

#include <stdint.h>

#include "lib/base/core/str.h"
#include "tools/lake/usage/record/usage_record.h"

enum { USAGE_OWNERS = 4096, USAGE_OWNER_LINE_BYTES = 2 * USAGE_TEXT_BYTES + USAGE_ACCOUNT_BYTES + 3 };

typedef struct usage_owner {
    char session[USAGE_TEXT_BYTES + 1];
    char account[USAGE_ACCOUNT_BYTES + 1];
} usage_owner;

typedef struct usage_owners {
    uint32_t count;
    uint32_t line;
    usage_owner rows[USAGE_OWNERS];
} usage_owners;

typedef enum { USAGE_OWNERS_OK = 0, USAGE_OWNERS_MALFORMED, USAGE_OWNERS_UNSORTED, USAGE_OWNERS_FULL } usage_owners_rc;

usage_owners_rc usage_owners_read(usage_owners *owners, core_str_t text);
const char *usage_owner_of(const usage_owners *owners, const char *session);
const char *usage_account_of(const usage_owners *owners, const usage_answer *answer);

#endif
