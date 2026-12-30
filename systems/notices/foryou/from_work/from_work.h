#ifndef SYSTEMS_NOTICES_FORYOU_FROM_WORK_FROM_WORK_H
#define SYSTEMS_NOTICES_FORYOU_FROM_WORK_FROM_WORK_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/mod/notice/catalog/notice_catalog.h"
#include "systems/notices/foryou/notice_kinds/notice_kinds.h"

enum {
    FROM_WORK_ROUND_MOST = 4,
    FROM_WORK_DAY_S = 86400,
    FROM_WORK_HOUR_S = 3600,
    FROM_WORK_MINUTE_S = 60,
    FROM_WORK_RAISE_MAX = sizeof(notice_raise) + NOTICE_TAIL_MOST,
    FROM_WORK_OVER_BYTES = sizeof(notice_over)
};

typedef enum {
    FROM_WORK_RAISED = 0,
    FROM_WORK_OVER,
    FROM_WORK_BAD_ARG,
    FROM_WORK_BAD_SOURCE,
    FROM_WORK_BAD_FACT,
    FROM_WORK_BAD_TEXT,
    FROM_WORK_TEXT_TOO_LONG,
    FROM_WORK_NO_ROOM
} from_work_result;

typedef enum {
    FROM_WORK_FACT_LIVE_ONLY_FOR_YOU = 1,
    FROM_WORK_FACT_READY_FOR_REVIEW,
    FROM_WORK_FACT_EXAMPLES_TO_CONFIRM,
    FROM_WORK_FACT_MOCKUPS_TO_LOOK_AT,
    FROM_WORK_FACT_PRIORITY_SET,
    FROM_WORK_FACT_AGENT_QUESTION,
    FROM_WORK_FACT_DONE,
    FROM_WORK_FACT_WENT_LIVE,
    FROM_WORK_FACT_FAILED_HANDLED
} from_work_fact_kind;

typedef enum {
    FROM_WORK_PLACE_UNKNOWN = 0,
    FROM_WORK_PLACE_LIVE = 1,
    FROM_WORK_PLACE_COPY = 2
} from_work_place_state;

typedef enum {
    FROM_WORK_WAIT_UNKNOWN = 0,
    FROM_WORK_WAIT_UNTIL = 1,
    FROM_WORK_WAIT_FOREVER = 2
} from_work_wait_mode;

typedef enum {
    FROM_WORK_HANDLE_UNKNOWN = 0,
    FROM_WORK_HANDLE_TRIED_AGAIN = 1,
    FROM_WORK_HANDLE_WAITS = 2,
    FROM_WORK_HANDLE_GIVEN_BACK = 3
} from_work_handling;

typedef struct from_work_key {
    uint64_t seq;
    uint32_t cluster;
    uint32_t epoch;
} from_work_key;

typedef struct from_work_out {
    uint8_t *bytes;
    size_t cap;
    uint32_t len;
} from_work_out;

typedef struct from_work_fact {
    from_work_fact_kind kind;
    from_work_key item;
    from_work_key ask;
    uint64_t source;
    uint32_t person;
    uint32_t place;
    uint32_t project;
    uint32_t holds_up;
    uint32_t round;
    uint32_t remarks_answered;
    uint32_t count;
    uint32_t until_s;
    uint32_t wait_seconds;
    core_str_t title;
    core_str_t app_name;
    core_str_t copy_reason;
    core_str_t proposed;
    core_str_t silence_means;
    core_str_t old_priority;
    core_str_t new_priority;
    core_str_t reason;
    core_str_t what_failed;
    from_work_place_state place_state;
    from_work_wait_mode wait_mode;
    from_work_handling handling;
    uint8_t source_system;
    bool holds_up_known;
    bool again;
} from_work_fact;

typedef struct from_work_over_fact {
    from_work_fact_kind kind;
    from_work_key key;
    uint64_t source;
    uint32_t person;
    uint8_t source_system;
    uint8_t how;
} from_work_over_fact;

__attribute__((warn_unused_result)) from_work_result from_work_raise(const from_work_fact *fact, from_work_out *out);
__attribute__((warn_unused_result)) from_work_result from_work_over(const from_work_over_fact *fact, from_work_out *out);

#endif
