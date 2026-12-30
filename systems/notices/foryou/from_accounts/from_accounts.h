#ifndef SYSTEMS_NOTICES_FORYOU_FROM_ACCOUNTS_FROM_ACCOUNTS_H
#define SYSTEMS_NOTICES_FORYOU_FROM_ACCOUNTS_FROM_ACCOUNTS_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/ds/emptyrule/emptyrule.h"
#include "lib/mod/notice/catalog/notice_catalog.h"
#include "systems/notices/foryou/notice_kinds/notice_kinds.h"

enum {
    FROM_ACCOUNTS_WINDOW_NONE = 0,
    FROM_ACCOUNTS_WINDOW_FIVE_HOURS = 1,
    FROM_ACCOUNTS_WINDOW_WEEK = 2,
    FROM_ACCOUNTS_PAYLOAD_MOST = sizeof(notice_raise) + NOTICE_TAIL_MOST,
    FROM_ACCOUNTS_RESET_WARN_S = 48u * 3600u
};

typedef enum {
    FROM_ACCOUNTS_TOO_FAST = 1,
    FROM_ACCOUNTS_TOO_SLOWLY,
    FROM_ACCOUNTS_PACE_OK,
    FROM_ACCOUNTS_USED_UP,
    FROM_ACCOUNTS_BACK,
    FROM_ACCOUNTS_EMPTY_EARLY,
    FROM_ACCOUNTS_RESET_UNUSED,
    FROM_ACCOUNTS_RESET_GONE,
    FROM_ACCOUNTS_MONEY_LIMIT,
    FROM_ACCOUNTS_MONEY_OPEN
} from_accounts_state;

typedef enum {
    FROM_ACCOUNTS_EVENT_NONE = 0,
    FROM_ACCOUNTS_EVENT_RAISE,
    FROM_ACCOUNTS_EVENT_OVER
} from_accounts_event;

typedef enum {
    FROM_ACCOUNTS_OK = 0,
    FROM_ACCOUNTS_STILL_WAITING,
    FROM_ACCOUNTS_CANNOT_TELL,
    FROM_ACCOUNTS_TOO_EARLY,
    FROM_ACCOUNTS_ALREADY_ENDED,
    FROM_ACCOUNTS_BAD_ARG,
    FROM_ACCOUNTS_NO_ACCOUNT,
    FROM_ACCOUNTS_NO_OWNER,
    FROM_ACCOUNTS_BAD_SOURCE,
    FROM_ACCOUNTS_BAD_STATE,
    FROM_ACCOUNTS_BAD_KIND,
    FROM_ACCOUNTS_NOT_LONGEST_WINDOW,
    FROM_ACCOUNTS_BAD_TIME,
    FROM_ACCOUNTS_BAD_TEXT
} from_accounts_rc;

typedef struct from_accounts_fact {
    uint64_t account;
    uint64_t source;
    uint32_t owner;
    uint32_t window;
    uint32_t group;
    uint32_t project;
    uint32_t place;
    uint32_t forecast_permille;
    uint32_t goal_permille;
    uint32_t until_s;
    uint32_t now_s;
    uint32_t holds_up;
    uint16_t over_kind;
    uint8_t source_system;
    from_accounts_state state;
    bool forecast_known;
    bool goal_known;
    bool until_known;
    bool holds_up_known;
    bool is_longest_window;
    bool account_answered;
    emptyrule_answer empty;
} from_accounts_fact;

typedef struct from_accounts_out {
    from_accounts_event event;
    uint16_t kind;
    uint32_t bytes_len;
    unsigned char bytes[FROM_ACCOUNTS_PAYLOAD_MOST];
} from_accounts_out;

__attribute__((warn_unused_result)) from_accounts_rc from_accounts_make(const from_accounts_fact *fact, from_accounts_out *out);
void from_accounts_subject(uint64_t account, uint32_t window, uint32_t group, uint8_t subject[NOTICE_SUBJECT_BYTES]);

#endif
