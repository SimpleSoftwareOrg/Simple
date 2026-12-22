#ifndef SYSTEMS_POSTING_EDITORIAL_POSTING_ASK_SRC_POSTING_ASK_WHEN_H
#define SYSTEMS_POSTING_EDITORIAL_POSTING_ASK_SRC_POSTING_ASK_WHEN_H

#include "systems/posting/editorial/editorial_rules/rules.h"
#include "systems/posting/editorial/posting_when/posting_when.h"
#include "systems/posting/editorial/posts/posts.h"
#include "systems/posting/editorial/publications/publications.h"
#include "systems/posting/editorial/schedule/schedule.h"

typedef struct posting_ask_when_facts {
    const rules_state *rules;
    const posts_state *posts;
    const publications_book *pubs;
    const schedule_state *schedule;
    rules_state *room;
} posting_ask_when_facts;

typedef struct posting_ask_when_wish {
    const posts_entry *entry;
    int64_t now_us;
    core_str_t local;
    uint8_t form;
    uint8_t reserved[7];
} posting_ask_when_wish;

typedef struct posting_ask_when_span {
    int64_t now_utc;
    int64_t start_utc;
    int32_t first_day;
    int32_t last_day;
    uint8_t channel;
    uint8_t reserved[7];
} posting_ask_when_span;

typedef struct posting_ask_when_clock {
    int32_t day;
    uint8_t hour;
    uint8_t minute;
    uint8_t reserved[2];
} posting_ask_when_clock;

bool posting_ask_when_book_days(const posting_ask_when_facts *facts, const posts_entry *entry,
                                const posting_ask_when_span *span);
uint8_t posting_ask_when_day_refusal(const rules_state *room, uint8_t channel, int32_t local_day);
bool posting_ask_when_nearest(const rules_state *room, const posting_ask_when_span *span,
                              const posting_ask_when_clock *wish, int64_t *out_utc);
posting_when_moment posting_ask_when_moment(const rules_state *rules, int64_t utc);
void posting_ask_when_choose(const posting_ask_when_facts *facts, const posting_ask_when_wish *ask,
                             posting_when_answer *answer);

#endif
