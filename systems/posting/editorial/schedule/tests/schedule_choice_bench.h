#ifndef SYSTEMS_POSTING_EDITORIAL_SCHEDULE_TESTS_SCHEDULE_CHOICE_BENCH_H
#define SYSTEMS_POSTING_EDITORIAL_SCHEDULE_TESTS_SCHEDULE_CHOICE_BENCH_H

#include <stdbool.h>
#include <stdint.h>

#include "systems/posting/editorial/schedule/schedule_choice.h"

enum {
    SCHEDULE_CHOICE_BENCH_CHANNEL = 1,
    SCHEDULE_CHOICE_BENCH_OTHER = 2,
    SCHEDULE_CHOICE_BENCH_WORDS = 4096
};

typedef struct schedule_choice_bench_post {
    int64_t due_utc;
    uint32_t serial;
    uint8_t post_tag;
    uint8_t event_tag;
    uint8_t channel;
    uint8_t state;
} schedule_choice_bench_post;

void schedule_choice_bench_open(void);
__attribute__((warn_unused_result)) rules_state *schedule_choice_bench_rules(void);
__attribute__((warn_unused_result)) schedule_state *schedule_choice_bench_schedule(void);
__attribute__((warn_unused_result)) publications_book *schedule_choice_bench_pubs(void);
__attribute__((warn_unused_result)) posts_entry *schedule_choice_bench_entry(void);

__attribute__((warn_unused_result)) int64_t schedule_choice_bench_utc(int32_t year, uint8_t month, uint8_t day, uint16_t clock);
__attribute__((warn_unused_result)) bool schedule_choice_bench_rhythm(const rules_cadence_set *rhythm);
__attribute__((warn_unused_result)) bool schedule_choice_bench_quiet_date(int32_t year, uint8_t month, uint8_t day);
__attribute__((warn_unused_result)) bool schedule_choice_bench_add_post(const schedule_choice_bench_post *post);
__attribute__((warn_unused_result)) bool schedule_choice_bench_add_sent(const schedule_choice_bench_post *post);
void schedule_choice_bench_set_now(int64_t now_utc);
void schedule_choice_bench_forget_now(void);

__attribute__((warn_unused_result)) posting_when_answer schedule_choice_bench_choose(uint8_t form, const char *local);
__attribute__((warn_unused_result)) posting_when_answer schedule_choice_bench_choose_text(uint8_t form, core_str_t local);
__attribute__((warn_unused_result)) const char *schedule_choice_bench_say(const posting_when_answer *answer, uint8_t mode);

#endif
