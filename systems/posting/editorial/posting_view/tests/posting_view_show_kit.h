#ifndef SYSTEMS_POSTING_EDITORIAL_POSTING_VIEW_TESTS_POSTING_VIEW_SHOW_KIT_H
#define SYSTEMS_POSTING_EDITORIAL_POSTING_VIEW_TESTS_POSTING_VIEW_SHOW_KIT_H

#include <stdbool.h>
#include <stdint.h>

#include "systems/posting/editorial/posting_view/tests/posting_view_bench.h"

enum {
    POSTING_VIEW_SHOW_KIT_NOW = 1800000000,
    POSTING_VIEW_SHOW_KIT_DAY = 86400,
    POSTING_VIEW_SHOW_KIT_CHAN = 1,
    POSTING_VIEW_SHOW_KIT_EVENT = 1,
    POSTING_VIEW_SHOW_KIT_POST = 1
};

typedef enum posting_view_show_kit_case {
    SHOW_KIT_DRAFT_READY = 0,
    SHOW_KIT_DRAFT_NEEDS = 1,
    SHOW_KIT_DRAFT_TWO_SHORT = 2,
    SHOW_KIT_DRAFT_TYPED = 3,
    SHOW_KIT_APPROVED_PLANNED = 4,
    SHOW_KIT_BEING_SENT = 5,
    SHOW_KIT_POSTED_ADDRESS = 6,
    SHOW_KIT_FAILED = 7,
    SHOW_KIT_UNKNOWN = 8,
    SHOW_KIT_MISSED = 9,
    SHOW_KIT_CHANGE_CAN_EDIT = 10,
    SHOW_KIT_CHANGE_NO_EDIT = 11,
    SHOW_KIT_WITHDRAWN_ONLINE = 12,
    SHOW_KIT_EVENT_HIDDEN = 13,
    SHOW_KIT_EVENT_REMOVED = 14,
    SHOW_KIT_REJECTED = 15,
    SHOW_KIT_NO_DESTINATION = 16,
    SHOW_KIT_CHANNEL_STOPPED = 17,
    SHOW_KIT_CHANNEL_OFF = 18,
    SHOW_KIT_CHANNEL_MANUAL = 19,
    SHOW_KIT_NO_TEXT = 20,
    SHOW_KIT_CYRILLIC_8192 = 21,
    SHOW_KIT_FOUR_PICTURES_ONE_BAD = 22,
    SHOW_KIT_PUBS_17 = 23,
    SHOW_KIT_UNKNOWN_ID = 24,
    SHOW_KIT_TAKEN_DOWN_TWICE = 25,
    SHOW_KIT_COUNT = 26
} posting_view_show_kit_case;

__attribute__((warn_unused_result)) bool posting_view_show_kit_open(posting_view_bench *bench);
void posting_view_show_kit_again(posting_view_bench *bench);
void posting_view_show_kit_seed(posting_view_show_kit_case which);
__attribute__((warn_unused_result)) bool posting_view_show_kit_render(posting_view_bench *bench, posting_view_show_kit_case which);
void posting_view_show_kit_cyrillic(char out[8193]);

#endif
