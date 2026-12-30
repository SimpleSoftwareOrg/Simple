#ifndef SYSTEMS_POSTING_EDITORIAL_STAFF_CHAT_STAFF_CHAT_H
#define SYSTEMS_POSTING_EDITORIAL_STAFF_CHAT_STAFF_CHAT_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "systems/posting/shared/posting_route/posting_route.h"

typedef enum staff_chat_clash {
    STAFF_CHAT_FREE = 0,
    STAFF_CHAT_SAME = 1,
    STAFF_CHAT_NAMED = 2
} staff_chat_clash;

__attribute__((warn_unused_result)) bool staff_chat_read(core_str_t text, int64_t *chat_id);
__attribute__((warn_unused_result)) staff_chat_clash staff_chat_check(core_str_t destination, int64_t chat_id);
__attribute__((warn_unused_result)) staff_chat_clash staff_chat_meets(const posting_route_table *places, int64_t chat_id);

#endif
