#ifndef SYSTEMS_POSTING_EDITORIAL_SCHEDULE_SCHEDULE_CHOICE_H
#define SYSTEMS_POSTING_EDITORIAL_SCHEDULE_SCHEDULE_CHOICE_H

#include "systems/posting/editorial/editorial_rules/rules.h"
#include "systems/posting/editorial/posting_when/posting_when.h"
#include "systems/posting/editorial/posts/posts.h"
#include "systems/posting/editorial/publications/publications.h"
#include "systems/posting/editorial/schedule/schedule.h"

typedef struct schedule_choice_facts {
    const rules_state *rules;
    const posts_state *posts;
    const publications_book *pubs;
    const schedule_state *schedule;
    rules_state *room;
} schedule_choice_facts;

typedef struct schedule_choice_wish {
    const posts_entry *entry;
    int64_t now_us;
    int64_t due_utc;
    core_str_t local;
    uint8_t form;
    uint8_t reserved[7];
} schedule_choice_wish;

typedef struct schedule_choice_span {
    int64_t now_utc;
    int64_t start_utc;
    int32_t first_day;
    int32_t last_day;
    uint8_t channel;
    uint8_t reserved[7];
} schedule_choice_span;

typedef struct schedule_choice_clock {
    int32_t day;
    uint8_t hour;
    uint8_t minute;
    uint8_t reserved[2];
} schedule_choice_clock;

__attribute__((warn_unused_result)) bool schedule_choice_book_days(const schedule_choice_facts *facts, const posts_entry *entry,
                                const schedule_choice_span *span);
__attribute__((warn_unused_result)) uint8_t schedule_choice_day_refusal(const rules_state *room, uint8_t channel, int32_t local_day);
__attribute__((warn_unused_result)) bool schedule_choice_all_days_quiet(const rules_state *rules, const posting_content_state *content,
                                                                        const posts_entry *entry, int64_t now_utc);
__attribute__((warn_unused_result)) bool schedule_choice_nearest(const rules_state *room, const schedule_choice_span *span,
                              const schedule_choice_clock *wish, int64_t *out_utc);
__attribute__((warn_unused_result)) posting_when_moment schedule_choice_day(int32_t local_day);
__attribute__((warn_unused_result)) posting_when_moment schedule_choice_moment(const rules_state *rules, int64_t utc);
void schedule_choice_make(const schedule_choice_facts *facts, const schedule_choice_wish *ask,
                             posting_when_answer *answer);
__attribute__((warn_unused_result)) bool schedule_choice_refuses_utc(const schedule_choice_facts *facts, const schedule_choice_wish *ask,
                                                                     posting_when_answer *answer);
__attribute__((warn_unused_result)) bool schedule_choice_is_open(const schedule_state *schedule, const posts_entry *entry, int64_t due_utc);
__attribute__((warn_unused_result)) bool schedule_choice_is_closed(const schedule_state *schedule, const posts_entry *entry, int64_t due_utc, uint8_t form);
__attribute__((warn_unused_result)) uint8_t schedule_choice_closed_way(const schedule_entry *plan);
__attribute__((warn_unused_result)) bool schedule_choice_may_plan(const posts_state *posts, const posts_entry *entry, int64_t due_utc,
                                                                  editorial_rejected *rejected);

#endif
