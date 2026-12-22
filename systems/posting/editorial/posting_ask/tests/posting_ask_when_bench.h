#ifndef SYSTEMS_POSTING_EDITORIAL_POSTING_ASK_TESTS_POSTING_ASK_WHEN_BENCH_H
#define SYSTEMS_POSTING_EDITORIAL_POSTING_ASK_TESTS_POSTING_ASK_WHEN_BENCH_H

#include <stdbool.h>
#include <stdint.h>

#include "systems/posting/editorial/posting_ask/src/posting_ask_when.h"

enum {
    POSTING_ASK_WHEN_BENCH_CHANNEL = 1,
    POSTING_ASK_WHEN_BENCH_OTHER = 2,
    POSTING_ASK_WHEN_BENCH_WORDS = 4096
};

typedef struct posting_ask_when_bench_post {
    int64_t due_utc;
    uint32_t serial;
    uint8_t post_tag;
    uint8_t event_tag;
    uint8_t channel;
    uint8_t state;
} posting_ask_when_bench_post;

void posting_ask_when_bench_open(void);
rules_state *posting_ask_when_bench_rules(void);
schedule_state *posting_ask_when_bench_schedule(void);
publications_book *posting_ask_when_bench_pubs(void);
posts_entry *posting_ask_when_bench_entry(void);

int64_t posting_ask_when_bench_utc(int32_t year, uint8_t month, uint8_t day, uint16_t clock);
bool posting_ask_when_bench_rhythm(const rules_cadence_set *rhythm);
bool posting_ask_when_bench_quiet_date(int32_t year, uint8_t month, uint8_t day);
bool posting_ask_when_bench_add_post(const posting_ask_when_bench_post *post);
bool posting_ask_when_bench_add_sent(const posting_ask_when_bench_post *post);
void posting_ask_when_bench_set_now(int64_t now_utc);
void posting_ask_when_bench_forget_now(void);

posting_when_answer posting_ask_when_bench_choose(uint8_t form, const char *local);
posting_when_answer posting_ask_when_bench_choose_text(uint8_t form, core_str_t local);
const char *posting_ask_when_bench_say(const posting_when_answer *answer, uint8_t mode);

#endif
