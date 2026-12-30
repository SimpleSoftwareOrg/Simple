#ifndef SYSTEMS_NOTICES_FORYOU_NOTICE_KINDS_NOTICE_KINDS_H
#define SYSTEMS_NOTICES_FORYOU_NOTICE_KINDS_NOTICE_KINDS_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/ds/noticeladder/noticeladder.h"
#include "lib/ds/noticerule/noticerule.h"
#include "lib/mod/notice/catalog/notice_catalog.h"

enum { NOTICE_KINDS_SILENCE_MOST = 120, NOTICE_KINDS_COUNT = 45, NOTICE_KINDS_HIGHEST = 50 };

typedef enum {
    NOTICE_KINDS_OPEN_NONE = 0,
    NOTICE_KINDS_OPEN_ITEM = 1,
    NOTICE_KINDS_OPEN_QUESTION = 2,
    NOTICE_KINDS_OPEN_ACT = 3,
    NOTICE_KINDS_OPEN_MACHINE = 4,
    NOTICE_KINDS_OPEN_ACCOUNT = 5,
    NOTICE_KINDS_OPEN_RUN = 6,
    NOTICE_KINDS_OPEN_APPLICATION = 7
} notice_kinds_open;

typedef enum { NOTICE_KINDS_DOOR_NONE = 0, NOTICE_KINDS_DOOR_NOTICE = 1, NOTICE_KINDS_DOOR_REQUEST = 2 } notice_kinds_door;

typedef enum {
    NOTICE_KIND_LIVE_ONLY_FOR_YOU = 1,
    NOTICE_KIND_READY_FOR_REVIEW = 2,
    NOTICE_KIND_EXAMPLES_TO_CONFIRM = 3,
    NOTICE_KIND_MOCKUPS_TO_LOOK_AT = 4,
    NOTICE_KIND_PRIORITY_SET = 5,
    NOTICE_KIND_AGENT_QUESTION = 6,
    NOTICE_KIND_IRREVERSIBLE_WAITS = 7,
    NOTICE_KIND_LIMIT_USED_TOO_FAST = 10,
    NOTICE_KIND_LIMIT_USED_TOO_SLOWLY = 11,
    NOTICE_KIND_LIMIT_USED_UP = 12,
    NOTICE_KIND_LIMIT_EMPTY_EARLY = 13,
    NOTICE_KIND_RESET_UNUSED = 14,
    NOTICE_KIND_MONEY_LIMIT_REACHED = 15,
    NOTICE_KIND_RELEASE_STOPPED = 18,
    NOTICE_KIND_ROLLBACK_FAILED = 19,
    NOTICE_KIND_MACHINE_LOST = 20,
    NOTICE_KIND_SINGLE_COPY_LEFT = 21,
    NOTICE_KIND_DISK_FILLS = 22,
    NOTICE_KIND_MACHINE_HEAT = 23,
    NOTICE_KIND_DISK_WEARS_OUT = 24,
    NOTICE_KIND_BUILD_SLOWER = 25,
    NOTICE_KIND_MACHINE_DOUBTED = 26,
    NOTICE_KIND_CAPACITY_SHORT = 27,
    NOTICE_KIND_PIECE_OVER_PRICE = 28,
    NOTICE_KIND_USAGE_PROPOSAL = 29,
    NOTICE_KIND_ACT_UNKNOWN_END = 30,
    NOTICE_KIND_NOTHING_LANDS = 31,
    NOTICE_KIND_EVENT_SET_ASIDE = 32,
    NOTICE_KIND_KEY_MISUSED = 33,
    NOTICE_KIND_KEY_TO_REPLACE = 34,
    NOTICE_KIND_SERVER_SILENT = 35,
    NOTICE_KIND_COPY_TOO_OLD = 36,
    NOTICE_KIND_COMMAND_STUCK = 37,
    NOTICE_KIND_ASKS_SAME_AGAIN = 38,
    NOTICE_KIND_DONE = 40,
    NOTICE_KIND_WENT_LIVE = 41,
    NOTICE_KIND_FAILED_HANDLED = 42,
    NOTICE_KIND_EXPLORER_FIND = 43,
    NOTICE_KIND_ODDITY_INVESTIGATED = 44,
    NOTICE_KIND_WATCHER_SILENT = 45,
    NOTICE_KIND_LIST_FULL = 46,
    NOTICE_KIND_KIND_OFTEN_WRONG = 47,
    NOTICE_KIND_TOO_MANY_SOUNDS = 48,
    NOTICE_KIND_NO_PHONE_WAY = 49,
    NOTICE_KIND_TOO_MUCH_TIME = 50
} notice_kind_number;

typedef struct notice_kind_answers {
    uint8_t count;
    const char *words[NOTICE_CHOICES_MOST];
} notice_kind_answers;

typedef struct notice_kind_row {
    uint16_t number;
    const char *name;
    noticerule_row rule;
    noticeladder_row ladder;
    notice_kinds_open opens;
    notice_kinds_door door;
    notice_kind_answers answers;
    const char *silence;
    uint8_t section;
    bool has_end;
    bool may_propose;
} notice_kind_row;

__attribute__((warn_unused_result)) const notice_kind_row *notice_kinds_by_number(uint16_t number);
__attribute__((warn_unused_result)) const notice_kind_row *notice_kinds_all(size_t *count);
__attribute__((warn_unused_result)) bool notice_kinds_row_ok(const notice_kind_row *row);

#endif
