#ifndef SYSTEMS_POSTING_EDITORIAL_POSTING_SETUP_SRC_POSTING_SETUP_SWITCH_H
#define SYSTEMS_POSTING_EDITORIAL_POSTING_SETUP_SRC_POSTING_SETUP_SWITCH_H

#include "systems/posting/editorial/channel_side/channel_side.h"
#include "systems/posting/editorial/posting_setup/src/posting_setup_internal.h"

enum { POSTING_SETUP_SWITCH_ROOM = 1024 };

typedef struct posting_setup_switch {
    const posting_setup_facts *from;
    int64_t now_us;
    uint8_t channel, is_off, said_before, said_after, reserved[4];
} posting_setup_switch;

uint32_t posting_setup_switch_posts(const posting_setup_switch *facts);
uint32_t posting_setup_switch_count_due(const posting_setup_switch *facts);
void posting_setup_switch_put_title(posting_view_buf *buf, const posting_setup_switch *facts, const posts_entry *entry);
void posting_setup_switch_put_time(posting_view_buf *buf, const rules_state *rules, int64_t utc);
void posting_setup_switch_put_going(posting_view_buf *buf, const posting_setup_switch *facts);
void posting_setup_switch_put_staying(posting_view_buf *buf, const posting_setup_switch *facts);
void posting_setup_switch_put_answer(posting_view_buf *buf, const posting_setup_switch *facts);

#endif
