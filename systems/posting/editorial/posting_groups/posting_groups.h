#ifndef SYSTEMS_POSTING_EDITORIAL_POSTING_GROUPS_POSTING_GROUPS_H
#define SYSTEMS_POSTING_EDITORIAL_POSTING_GROUPS_POSTING_GROUPS_H

#include <stdint.h>

#include "systems/posting/editorial/catalog/editorial_catalog.h"
#include "systems/posting/editorial/posting_lines/posting_lines.h"

enum {
    POSTING_ALERT_ARG_NONE = 0,
    POSTING_ALERT_ARG_POST = 1,
    POSTING_ALERT_ARG_PUB = 2,
    POSTING_ALERT_ARG_CHANNEL = 3,
    POSTING_ALERT_ARG_JOB = 4,
    POSTING_ALERT_ARG_SITE = 5
};

typedef struct posting_group {
    uint32_t count;
    int64_t oldest_us;
    uint8_t subject[EDITORIAL_ID_BYTES];
    uint8_t channel;
    uint8_t reason;
    uint8_t has;
    uint8_t reserved;
    uint16_t site_id;
    uint32_t others;
    uint32_t refused;
    uint32_t reserved_pad;
    const char *others_label;
} posting_group;

typedef struct posting_group_line {
    const char *label;
    const char *action;
    uint8_t arg;
    uint8_t reserved[7];
} posting_group_line;

enum { POSTING_VIEW_ROW_POST = 0, POSTING_VIEW_ROW_PUB = 1, POSTING_VIEW_ROW_HELD = 2 };

enum {
    POSTING_VIEW_GROUP_NONE = 0,
    POSTING_VIEW_GROUP_PICTURES = 1,
    POSTING_VIEW_GROUP_DRAFTS = 2,
    POSTING_VIEW_GROUP_STALE = 3,
    POSTING_VIEW_GROUP_HELD = 4,
    POSTING_VIEW_GROUP_WAITS = 5,
    POSTING_VIEW_GROUP_UNKNOWN = 6,
    POSTING_VIEW_GROUP_PACKS = 7,
    POSTING_VIEW_GROUP_STOPPED = 8,
    POSTING_VIEW_GROUP_MISSED = 9,
    POSTING_VIEW_GROUP_LOST = 10,
    POSTING_VIEW_GROUP_FAILED = 11,
    POSTING_VIEW_GROUP_NO_TIME = 12,
    POSTING_VIEW_GROUP_BEGUN = 13,
    POSTING_VIEW_GROUP_KEPT = 14,
    POSTING_VIEW_GROUP_NOWHERE = 15,
    POSTING_VIEW_GROUP_PAUSED = 16,
    POSTING_VIEW_GROUP_HELD_BACK = 17,
    POSTING_VIEW_GROUP_DISABLED = 18,
    POSTING_VIEW_GROUP_QUIET = 19,
    POSTING_VIEW_GROUP_NOT_SENT = 20,
    POSTING_VIEW_GROUPS = 21
};

typedef struct posting_group_wait {
    posting_group_line line;
    uint8_t kind;
    uint8_t reserved[7];
} posting_group_wait;

extern const posting_group_wait posting_groups_waiting[POSTING_VIEW_GROUPS - 1];

__attribute__((warn_unused_result)) uint8_t posting_groups_on_page(uint8_t group, uint8_t post_state);
void posting_groups_note(posting_group *group, int64_t stamp_us, const uint8_t subject[EDITORIAL_ID_BYTES]);
void posting_groups_put_arg(posting_view_buf *buf, uint8_t arg, const posting_group *group);
void posting_groups_put_line(posting_view_buf *buf, int64_t now_us, const posting_group *group,
                             const posting_group_line *desc);

#endif
