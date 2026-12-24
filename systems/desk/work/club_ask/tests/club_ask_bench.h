#ifndef SYSTEMS_DESK_WORK_CLUB_ASK_TESTS_CLUB_ASK_BENCH_H
#define SYSTEMS_DESK_WORK_CLUB_ASK_TESTS_CLUB_ASK_BENCH_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/rt/evtest/evtest.h"
#include "systems/desk/work/club_ask/club_ask.h"

enum { ASK_SITE = 3, ASK_RUN = 7, ASK_LEASE = 42, ASK_BODY_ROOM = 8192 };

typedef struct ask_words {
    const char *status;
    const char *before;
    const char *job_id;
    const char *content;
    const char *text;
    const char *playbook;
    const char *account;
    const char *more;
    uint64_t lease_seq;
    uint64_t question;
    int64_t lease_end_s;
    uint32_t site;
    uint32_t flags;
    uint32_t code;
} ask_words;

typedef struct ask_mail {
    const char *body;
    uint16_t status;
    uint8_t outcome;
    uint8_t blob_fault;
    int64_t at_s;
} ask_mail;

extern const int64_t ask_now;
extern club_ask_state ask_storage;
extern evtest_kit ask_kit;
extern const char ask_key_value[];

bool ask_send(uint16_t kind, const void *payload, uint32_t bytes, int64_t at_s);
bool ask_open(void);
bool ask_config(void);
work_club_job_content ask_job(void);
bool ask_job_sent(const work_club_job_content *job);
bool ask_terms(const char *account);
bool ask_ready(void);
work_yes_wanted ask_question(uint64_t number, uint8_t before);
bool ask_ask(const work_yes_wanted *question, int64_t at_s);
bool ask_go(int64_t at_s);
bool ask_asked(uint64_t number, uint8_t before);
bool ask_tick(uint32_t missed, int64_t at_s);
ask_words ask_words_of(uint64_t number, const char *before);
const char *ask_go_body(const ask_words *words);
const char *ask_stop_body(const ask_words *words);
const char *ask_body(const char *inner, bool is_error);
bool ask_mailed(const ask_mail *mail);
uint32_t ask_count(uint16_t kind);
uint32_t ask_answers(work_yes_answered *answer);
bool ask_outputs_hold(const char *text, uint16_t but_not_in);

#endif
