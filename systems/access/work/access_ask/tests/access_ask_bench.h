#ifndef SYSTEMS_ACCESS_WORK_ACCESS_ASK_TESTS_ACCESS_ASK_BENCH_H
#define SYSTEMS_ACCESS_WORK_ACCESS_ASK_TESTS_ACCESS_ASK_BENCH_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/mod/acts/catalog/acts_rules.h"
#include "lib/mod/keyring/catalog/keyring_catalog.h"
#include "lib/mod/looks/catalog/looks_catalog.h"
#include "lib/mod/members/catalog/members_catalog.h"
#include "lib/mod/passkeys/catalog/passkeys_rules.h"
#include "lib/rt/evtest/evtest.h"
#include "systems/access/work/access_ask/access_ask.h"

enum {
    ACCESS_ASK_BENCH_TAIL_MAX = 65472,
    ACCESS_ASK_BENCH_SLOT_BYTES = 8192,
    ACCESS_ASK_BENCH_OUTS = 2,
    ACCESS_ASK_BENCH_MISSING_NONE = 9
};

static const int64_t ACCESS_ASK_BENCH_T0 = 1798106400000000;
static const int64_t ACCESS_ASK_BENCH_DAY = 86400000000;

typedef struct access_ask_world {
    people_members members;
    people_owners owners;
    people_teams teams;
    people_invites invites;
    passkeys_keys keys;
    passkeys_sessions sessions;
    acts_waiting waiting;
    keyring_openers openers;
    keyring_waiting asked;
} access_ask_world;

typedef struct access_ask_book_slot {
    unsigned char bytes[ACCESS_ASK_BENCH_SLOT_BYTES];
    uint32_t len;
    uint16_t kind;
    uint16_t reserved;
} access_ask_book_slot;

typedef struct access_ask_book {
    access_ask_book_slot slots[ACCESS_ASK_BENCH_OUTS];
    uint32_t reserves;
    uint32_t commits;
} access_ask_book;

typedef struct access_ask_scene {
    const unsigned char *tail;
    uint32_t tail_bytes;
    int64_t time_us;
    uint64_t seq;
    bool with_scratch;
    uint8_t missing;
} access_ask_scene;

__attribute__((warn_unused_result)) bool access_ask_bench_open(void);
void access_ask_bench_reset(void);
__attribute__((warn_unused_result)) bool access_ask_bench_sync(void);
__attribute__((warn_unused_result)) access_ask_world *access_ask_bench_world(void);
__attribute__((warn_unused_result)) evtest *access_ask_bench_get(void);
__attribute__((warn_unused_result)) call_request access_ask_bench_make(uint32_t person, uint8_t caller, uint16_t tool, uint32_t args_bytes);
__attribute__((warn_unused_result)) evtest_rc access_ask_bench_send(const call_request *call, const void *tail, uint32_t tail_bytes, bool stored);
__attribute__((warn_unused_result)) evtest_rc access_ask_bench_call(uint32_t person, uint8_t caller, uint16_t tool, const char *json);
__attribute__((warn_unused_result)) evtest_rc access_ask_bench_call_at(uint32_t person, uint16_t tool, const char *json, int64_t time_us);
__attribute__((warn_unused_result)) bool access_ask_bench_answer_at(uint32_t index, access_answered *out, const unsigned char **tail);
__attribute__((warn_unused_result)) bool access_ask_bench_output_at(uint32_t index, ev_head *head, const unsigned char **payload);
__attribute__((warn_unused_result)) bool access_ask_bench_direct(const access_ask_scene *scene, const call_request *call, access_ask_book *book);

#endif
