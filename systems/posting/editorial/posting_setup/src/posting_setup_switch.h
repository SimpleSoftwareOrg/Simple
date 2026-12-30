#ifndef SYSTEMS_POSTING_EDITORIAL_POSTING_SETUP_SRC_POSTING_SETUP_SWITCH_H
#define SYSTEMS_POSTING_EDITORIAL_POSTING_SETUP_SRC_POSTING_SETUP_SWITCH_H

#include "systems/posting/editorial/channel_side/channel_side.h"
#include "systems/posting/editorial/drafting/drafting.h"
#include "systems/posting/editorial/editorial_rules/rules.h"
#include "systems/posting/editorial/posting_ask/posting_ask.h"
#include "systems/posting/editorial/posting_lines/posting_lines.h"
#include "systems/posting/editorial/posting_out/posting_out.h"
#include "systems/posting/editorial/posts/posts.h"
#include "systems/posting/editorial/schedule/schedule.h"
#include "systems/posting/editorial/week_batch/week_batch.h"
#include "systems/posting/shared/posting_content/posting_content.h"

enum { POSTING_SETUP_SWITCH_ROOM = 1024 };

typedef struct posting_setup_facts {
    const void *owners;
    const posting_ask_access *access;
    const rules_state *rules;
    const drafting_state *drafting;
    const schedule_state *schedule;
    const posting_content_state *content;
    const posts_state *posts;
    const week_batch_state *week_batch;
} posting_setup_facts;

typedef struct posting_setup_switch {
    const posting_setup_facts *from;
    int64_t now_us;
    uint8_t channel, is_shut, said_before, said_after, reserved[4];
} posting_setup_switch;

__attribute__((warn_unused_result)) uint32_t posting_setup_switch_posts(const posting_setup_switch *facts);
__attribute__((warn_unused_result)) uint32_t posting_setup_switch_count_due(const posting_setup_switch *facts);
void posting_setup_switch_put_time(posting_view_buf *buf, const rules_state *rules, int64_t utc);
void posting_setup_switch_put_going(posting_view_buf *buf, const posting_setup_switch *facts);
void posting_setup_switch_put_first(posting_view_buf *buf, const posting_setup_switch *facts, const posting_out_first *first);
void posting_setup_switch_put_staying(posting_view_buf *buf, const posting_setup_switch *facts);
void posting_setup_switch_put_answer(posting_view_buf *buf, const posting_setup_switch *facts);
void posting_setup_impact_put(posting_view_buf *buf, const posting_setup_facts *facts, const rules_state *after,
                              uint8_t channel);

#endif
