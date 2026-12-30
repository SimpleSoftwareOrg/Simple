#ifndef SYSTEMS_ACCESS_WORK_ACCESS_VIEW_TESTS_ACCESS_VIEW_BENCH_H
#define SYSTEMS_ACCESS_WORK_ACCESS_VIEW_TESTS_ACCESS_VIEW_BENCH_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/mod/acts/catalog/acts_rules.h"
#include "lib/mod/looks/catalog/looks_catalog.h"
#include "lib/mod/passkeys/catalog/passkeys_rules.h"
#include "lib/rt/evcontract/evcontract.h"
#include "lib/rt/evtest/evtest.h"
#include "systems/access/work/access_view/access_view.h"

enum {
    ACCESS_VIEW_BENCH_BOOK_BYTES = 70000,
    ACCESS_VIEW_BENCH_TAIL_MAX = 4096,
    ACCESS_VIEW_BENCH_SLOT_ANSWERED = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 0,
    ACCESS_VIEW_BENCH_SLOT_ACTS_ASKED = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 1,
    ACCESS_VIEW_BENCH_SLOT_ACTS_ACCEPTED = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 2,
    ACCESS_VIEW_BENCH_SLOT_TEAM_LEFT = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 3,
    ACCESS_VIEW_BENCH_SLOT_OPENER_ASKED = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 4,
    ACCESS_VIEW_BENCH_SLOT_LOOKS_ASKED = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 5,
    ACCESS_VIEW_BENCH_SLOT_LOOKS_NOTED = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 6,
    ACCESS_VIEW_BENCH_SLOT_CALL_REPLY = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 7
};

static const int64_t ACCESS_VIEW_BENCH_T0 = 1798106400000000;
static const int64_t ACCESS_VIEW_BENCH_DAY = 86400000000;
static const uint64_t ACCESS_VIEW_BENCH_LOOK = (uint64_t)ROWS_LOOK_MARK << ROWS_LOOK_BIT;

typedef struct access_view_bench_book {
    unsigned char bytes[ACCESS_VIEW_BENCH_BOOK_BYTES];
    uint32_t reserved_bytes;
    uint16_t reserved_kind;
    uint32_t reserves;
    uint32_t commits;
} access_view_bench_book;

typedef struct access_view_bench_world {
    people_members members;
    people_teams teams;
    people_invites invites;
    passkeys_keys keys;
    passkeys_sessions sessions;
    acts_waiting waiting;
    keyring_keys book;
    keyring_openers openers;
    access_view_state own;
    int64_t now_us;
} access_view_bench_world;

typedef struct access_view_bench_feed_item {
    uint16_t kind;
    uint64_t seq;
    uint64_t cause;
    const void *payload;
    uint32_t bytes;
    const unsigned char *tail;
    uint32_t tail_bytes;
} access_view_bench_feed_item;

__attribute__((warn_unused_result)) access_view_bench_world *access_view_bench_get_world(void);
__attribute__((warn_unused_result)) access_view_bench_book *access_view_bench_get_book(void);
void access_view_bench_reset(void);
void access_view_bench_load_fixture(void);
void access_view_bench_set_time(int64_t now_us);
void access_view_bench_feed_item_run(const access_view_bench_feed_item *item);
void access_view_bench_feed(uint16_t kind, uint64_t seq, uint64_t cause, const void *payload);
void access_view_bench_feed_tail(uint16_t kind, uint64_t seq, uint64_t cause, const unsigned char *tail);
void access_view_bench_call(const access_answered *answered, const char *tail, uint32_t tail_bytes);
void access_view_bench_ask_list(uint16_t tool, uint32_t person, uint8_t caller, uint64_t after);
void access_view_bench_ask_data(uint16_t tool, uint32_t person, uint8_t caller, uint64_t after);
__attribute__((warn_unused_result)) bool access_view_bench_reply_fixed(call_reply *fixed);
__attribute__((warn_unused_result)) bool access_view_bench_render(char *place, size_t capacity, core_str_t *shown);
__attribute__((warn_unused_result)) bool access_view_bench_text_is(const char *expected, bool is_error, uint64_t conn);
__attribute__((warn_unused_result)) uint64_t access_view_bench_ref(uint32_t person, uint32_t project);
void access_view_bench_fill_long_acts(uint32_t count, uint64_t first_act, uint16_t text_len);
void access_view_bench_fill_sessions(uint32_t count, uint32_t first_session);
void access_view_bench_corrupt_counts(void);
__attribute__((warn_unused_result)) bool access_view_bench_page_is(const char *first, const char *last);
__attribute__((warn_unused_result)) const unsigned char *access_view_bench_tail(uint32_t *bytes);
void access_view_bench_set_null_read(uint32_t index);

#endif
