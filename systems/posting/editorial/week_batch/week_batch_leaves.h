#ifndef SYSTEMS_POSTING_EDITORIAL_WEEK_BATCH_WEEK_BATCH_LEAVES_H
#define SYSTEMS_POSTING_EDITORIAL_WEEK_BATCH_WEEK_BATCH_LEAVES_H

#include <stdint.h>

#include "systems/posting/editorial/editorial_rules/rules.h"
#include "systems/posting/editorial/posting_when/posting_when.h"
#include "systems/posting/editorial/posts/posts.h"
#include "systems/posting/editorial/publications/publications.h"
#include "systems/posting/editorial/schedule/schedule.h"
#include "systems/posting/editorial/week_batch/week_batch.h"

typedef struct posting_view_plan_facts {
    const rules_state *rules;
    const posts_state *posts;
    const publications_book *pubs;
    const schedule_state *schedule;
    const week_batch_state *week_batch;
    const posting_content_state *content;
    rules_state *room;
    int64_t now_us;
} posting_view_plan_facts;

__attribute__((warn_unused_result)) posting_when_plan posting_view_plan_of(const rules_state *rules, const week_batch_outlook *outlook);
__attribute__((warn_unused_result)) int64_t posting_view_latest_for(const posting_view_plan_facts *facts, const posts_entry *entry);
__attribute__((warn_unused_result)) posting_when_plan posting_view_plan_for(const posting_view_plan_facts *facts, const posts_entry *entry);

#endif
