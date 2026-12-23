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
    const char *others_label;
} posting_group;

typedef struct posting_group_line {
    const char *label;
    const char *action;
    uint8_t arg;
    uint8_t reserved[7];
} posting_group_line;

void posting_groups_note(posting_group *group, int64_t stamp_us, const uint8_t subject[EDITORIAL_ID_BYTES]);
void posting_groups_put_arg(posting_view_buf *buf, uint8_t arg, const posting_group *group);
void posting_groups_put_line(posting_view_buf *buf, int64_t now_us, const posting_group *group,
                             const posting_group_line *desc);

#endif
