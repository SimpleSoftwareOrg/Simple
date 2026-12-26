#ifndef LIB_MOD_MEMBERS_PEOPLE_BOOK_TESTS_PEOPLE_BOOK_BENCH_H
#define LIB_MOD_MEMBERS_PEOPLE_BOOK_TESTS_PEOPLE_BOOK_BENCH_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/mod/acts/catalog/acts_catalog.h"
#include "lib/mod/caller/catalog/caller_catalog.h"
#include "lib/mod/clock/catalog/clock_catalog.h"
#include "lib/mod/members/people_book/people_book.h"
#include "lib/rt/evtest/evtest.h"

enum {
    PEOPLE_BENCH_OWNERS_SET = 4096,
    PEOPLE_BENCH_OWNER_ACCEPTED = 4097,
    PEOPLE_BENCH_PERSON_ADDED = 4098,
    PEOPLE_BENCH_PERSON_REMOVED = 4099,
    PEOPLE_BENCH_TEAM_JOINED = 4100,
    PEOPLE_BENCH_TEAM_LEFT = 4101,
    PEOPLE_BENCH_INVITE_MADE = 4102,
    PEOPLE_BENCH_INVITE_ENDED = 4103,
    PEOPLE_BENCH_PERSON_SEALED = 4104,
    PEOPLE_BENCH_INVITE_SEALED = 4105,
    PEOPLE_BENCH_ACT_ACCEPTED = 4106,
    PEOPLE_BENCH_ACT_ENDED = 4107,
    PEOPLE_BENCH_ASK = 4108,
    PEOPLE_BENCH_KNOWN = 4109,
    PEOPLE_BENCH_REFUSED = 4110,
    PEOPLE_BENCH_GONE = 4111,
    PEOPLE_BENCH_TICK = 4112,
    PEOPLE_BENCH_WAKE = 4113
};

enum { PEOPLE_BENCH_SECOND = 1000000, PEOPLE_BENCH_DAY_S = 86400, PEOPLE_BENCH_KEY = 3, PEOPLE_BENCH_ANNA = 1, PEOPLE_BENCH_TEXT = 40 };

typedef struct people_bench_text {
    char address[PEOPLE_BENCH_TEXT];
    char name[PEOPLE_BENCH_TEXT];
} people_bench_text;

typedef struct people_bench_wish {
    uint16_t kind;
    uint32_t whose;
    uint32_t project;
    uint32_t agreer;
} people_bench_wish;

extern const int64_t people_bench_t0;
extern const int64_t people_bench_week_us;

bool people_book_bench_open(bool judge_wakes);
bool people_book_bench_open_with_anna(void);
evtest_kit *people_book_bench_kit(void);
people_lists people_book_bench_lists(void);
const people_agreed *people_book_bench_agreed(void);
const people_run *people_book_bench_run(void);
void people_book_bench_copy(people_book_state *copy);

int64_t people_book_bench_now(void);
void people_book_bench_at(int64_t time_us);
bool people_book_bench_step(uint16_t kind, const void *payload, uint32_t length);
bool people_book_bench_start(uint64_t starts);

void people_book_bench_digest(uint32_t address, uint16_t digest_key, uint8_t digest[PEOPLE_DIGEST_BYTES]);
people_bench_text people_book_bench_text(uint32_t address);
bool people_book_bench_owners(const uint32_t *addresses, uint32_t count, uint16_t digest_key);
bool people_book_bench_one_owner(uint32_t address);

people_person_added people_book_bench_adding(uint32_t person, uint32_t address, uint32_t invite);
bool people_book_bench_add_with(const people_person_added *event, const people_bench_text *text);
bool people_book_bench_add(uint32_t person, uint32_t address, uint32_t invite);
bool people_book_bench_code(uint32_t person);
bool people_book_bench_bring(uint32_t person, uint32_t address);

people_invite_made people_book_bench_inviting(uint32_t invite, uint32_t address);
bool people_book_bench_invite_with(const people_invite_made *event, const people_bench_text *text);
bool people_book_bench_invite(uint32_t invite, uint32_t address);

people_person_sealed people_book_bench_sealing(uint32_t person, uint32_t address, uint16_t digest_key);
bool people_book_bench_seal_with(const people_person_sealed *event, const people_bench_text *text);
people_invite_sealed people_book_bench_sealing_invite(uint32_t invite, uint32_t address, uint16_t digest_key);
bool people_book_bench_seal_invite_with(const people_invite_sealed *event, const people_bench_text *text);

bool people_book_bench_remove(uint32_t person, uint32_t by_person, uint8_t why);
acts_accepted people_book_bench_yes(const people_bench_wish *wish);
bool people_book_bench_accept(const acts_accepted *event);
bool people_book_bench_tick(void);
uint32_t people_book_bench_agree(const people_bench_wish *wish);

bool people_book_bench_ask(uint32_t address, uint16_t digest_key);
uint32_t people_book_bench_answer(uint32_t address, uint16_t digest_key);

uint32_t people_book_bench_count(uint16_t kind);
bool people_book_bench_said(uint16_t kind, uint32_t which, void *event, uint32_t bytes);
bool people_book_bench_is_owner(uint32_t person);
bool people_book_bench_is_here(uint32_t person);

#endif
