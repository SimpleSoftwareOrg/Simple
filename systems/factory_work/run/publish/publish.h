#ifndef SYSTEMS_FACTORY_WORK_RUN_PUBLISH_PUBLISH_H
#define SYSTEMS_FACTORY_WORK_RUN_PUBLISH_PUBLISH_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "systems/factory_work/run/patch/patch.h"
#include "systems/factory_work/run/report/report.h"

enum {
    PUBLISH_NAME_MAX = 40,
    PUBLISH_HEAD_MAX = 48,
    PUBLISH_NAME_HASH_BYTES = 4,
    PUBLISH_HASH_BYTES = 32,
    PUBLISH_HEAD_HEX = 40,
    PUBLISH_TITLE_MAX = 200,
    PUBLISH_TITLE_ROOM = 208,
    PUBLISH_MESSAGE_MAX = 512,
    PUBLISH_BODY_MAX = 16384,
    PUBLISH_REQUEST_MAX = 24576,
    PUBLISH_NUMBER_DIGITS = 9,
    PUBLISH_PROGRAMS = 16
};

typedef enum publish_step {
    PUBLISH_STEP_REF = 0,
    PUBLISH_STEP_COPY = 1,
    PUBLISH_STEP_SWITCH = 2,
    PUBLISH_STEP_APPLY = 3,
    PUBLISH_STEP_COMMIT = 4,
    PUBLISH_STEP_HEAD = 5,
    PUBLISH_STEP_PUSH = 6,
    PUBLISH_STEP_FIND = 7,
    PUBLISH_STEP_MAKE = 8,
    PUBLISH_STEP_MESSAGE = 9,
    PUBLISH_STEP_REQUEST = 10,
    PUBLISH_STEP_DIFF = 11,
    PUBLISH_STEP_FETCH = 12,
    PUBLISH_STEP_FETCHED = 13,
    PUBLISH_STEP_THERE = 14,
    PUBLISH_STEP_SCAN = 15
} publish_step;

typedef struct publish_card {
    uint64_t run_id;
    uint32_t issue;
    uint32_t title_len;
    const char *title;
    const uint8_t *hash;
    const patch_sum *sum;
    const report *agent;
    const char *unfinished;
} publish_card;

typedef struct publish_room {
    char body[PUBLISH_BODY_MAX];
    char text[PUBLISH_REQUEST_MAX];
    char title[PUBLISH_TITLE_ROOM];
    char head[PUBLISH_HEAD_MAX];
} publish_room;

_Static_assert(sizeof(publish_card) == 56, "a publish card is 56 bytes");
_Static_assert(sizeof(publish_room) == PUBLISH_BODY_MAX + PUBLISH_REQUEST_MAX + PUBLISH_TITLE_ROOM + PUBLISH_HEAD_MAX,
               "the publish room has no padding");
_Static_assert(PATCH_ROWS_BYTES + REPORT_CHECKS * (REPORT_COMMAND + 8) + REPORT_DONE_BYTES + 1024 < PUBLISH_BODY_MAX,
               "every body fits");

extern const char publish_branch_prefix[];
extern const char *const publish_programs[PUBLISH_PROGRAMS];

__attribute__((warn_unused_result)) const char *publish_unfinished(uint8_t outcome, uint8_t cause);
__attribute__((warn_unused_result)) size_t publish_name(const publish_card *card, char *text, size_t cap);
__attribute__((warn_unused_result)) size_t publish_title(const publish_card *card, char *text, size_t cap);
__attribute__((warn_unused_result)) size_t publish_message(const publish_card *card, char *text, size_t cap);
__attribute__((warn_unused_result)) size_t publish_request(const publish_card *card, publish_room *room);
__attribute__((warn_unused_result)) bool publish_read_ref(const unsigned char *bytes, size_t len, const char *name, char *head);
__attribute__((warn_unused_result)) bool publish_read_head(const unsigned char *bytes, size_t len, char *head);
__attribute__((warn_unused_result)) bool publish_read_number(const unsigned char *bytes, size_t len, uint32_t *number);

#endif
