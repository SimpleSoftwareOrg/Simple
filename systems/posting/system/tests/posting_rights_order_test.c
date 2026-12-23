#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/mod/call/catalog/call_catalog.h"
#include "lib/view/rows/rows.h"
#include "systems/posting/system/tests/posting_bench.h"
#include "systems/venue/people/catalog/people_catalog.h"

static posting_bench rights_bench;
static evwire_report rights_report;
static unsigned char rights_buf[256];
static char rights_text[2048];
static uint16_t rights_error;

static const char *const RIGHTS_OWNER = "first@venue-example.test";
static const char *const RIGHTS_LEAVER = "second@venue-example.test";

static void posting_rights_order_send(ctest_t *test, uint16_t kind, uint32_t len) {
    CHECK_EQ_I64(test, posting_bench_routed(&rights_bench, kind, rights_buf, len), EVSTEP_DONE);
}

static void posting_rights_order_add(ctest_t *test, uint32_t person, const char *email) {
    static const char name[] = "Invented";
    people_added item = {.person = person, .name_bytes = sizeof name - 1u, .email_bytes = (uint16_t)strlen(email)};
    memcpy(rights_buf, &item, sizeof item);
    memcpy(rights_buf + sizeof item, name, item.name_bytes);
    memcpy(rights_buf + sizeof item + item.name_bytes, email, item.email_bytes);
    posting_rights_order_send(test, POSTING_FOREIGN_PEOPLE_ADDED,
                              (uint32_t)sizeof item + item.name_bytes + item.email_bytes);
}

static void posting_rights_order_seed(ctest_t *test) {
    people_owners_seeded item = {.count = 2u, .email_1_bytes = (uint8_t)strlen(RIGHTS_OWNER),
                                 .email_2_bytes = (uint8_t)strlen(RIGHTS_LEAVER)};
    memcpy(rights_buf, &item, sizeof item);
    memcpy(rights_buf + sizeof item, RIGHTS_OWNER, item.email_1_bytes);
    memcpy(rights_buf + sizeof item + item.email_1_bytes, RIGHTS_LEAVER, item.email_2_bytes);
    posting_rights_order_send(test, POSTING_FOREIGN_PEOPLE_OWNERS_SEEDED,
                              (uint32_t)sizeof item + item.email_1_bytes + item.email_2_bytes);
}

static void posting_rights_order_open(ctest_t *test) {
    people_removed gone = {.person = 2u};
    ev_started started = {.starts = 1u};
    CHECK(test, posting_bench_open(&rights_bench, EVWIRE_STRICT, &rights_report));
    CHECK_EQ_I64(test, posting_bench_step(&rights_bench, EV_KIND_STARTED, &started, sizeof started), EVSTEP_DONE);
    posting_rights_order_seed(test);
    posting_rights_order_add(test, 1u, RIGHTS_OWNER);
    simclock_wall_set(&rights_bench.clock, POSTING_BENCH_START_UTC + INT64_C(1576800000), 0u);
    posting_rights_order_add(test, 2u, RIGHTS_LEAVER);
    simclock_wall_set(&rights_bench.clock, POSTING_BENCH_START_UTC, 0u);
    memcpy(rights_buf, &gone, sizeof gone);
    posting_rights_order_send(test, POSTING_FOREIGN_PEOPLE_REMOVED, sizeof gone);
}

static void posting_rights_order_read(ctest_t *test, uint16_t reply_kind) {
    const posting_bench_record *record = posting_bench_first_kind(&rights_bench, reply_kind);
    call_reply reply;
    core_buf_t out;
    rights_text[0] = '\0';
    CHECK(test, record != NULL);
    if (record == NULL) return;
    memcpy(&reply, record->payload, sizeof reply);
    rights_error = reply.is_error;
    CHECK(test, core_buf_init(&out, rights_text, sizeof rights_text - 1u));
    CHECK(test, rows_render(record->payload + sizeof reply, record->head.len - sizeof reply, &out) == ROWS_RENDERED);
    rights_text[out.len] = '\0';
}

typedef struct posting_rights_order_call {
    uint16_t slot;
    uint16_t tool;
    uint16_t reply_kind;
} posting_rights_order_call;

static void posting_rights_order_ask(ctest_t *test, const posting_rights_order_call *call, uint32_t person) {
    static const char args[] = "{}";
    call_request request = {.ticket = {.conn = rights_bench.next_seq, .person = person,
                                       .tool = call->tool, .caller = 1u},
                            .starts = 1u, .address = {.system = 1u, .slot = call->slot},
                            .args_bytes = sizeof args - 1u};
    memcpy(rights_buf, &request, sizeof request);
    memcpy(rights_buf + sizeof request, args, sizeof args - 1u);
    posting_rights_order_send(test, POSTING_FOREIGN_CALL_REQUEST_7, (uint32_t)(sizeof request + sizeof args - 1u));
    posting_rights_order_read(test, call->reply_kind);
}

static void posting_rights_order_expect(ctest_t *test, const posting_rights_order_call *call) {
    posting_rights_order_open(test);
    posting_rights_order_ask(test, call, 1u);
    CHECK_EQ_U64(test, rights_error, 0u);
    posting_rights_order_ask(test, call, 2u);
    CHECK_EQ_U64(test, rights_error, 1u);
    CHECK(test, strstr(rights_text, "Refused: only an active owner may use ") == rights_text);
}

static void t_editorial_refuses_the_removed_owner(ctest_t *test) {
    posting_rights_order_call call = {.slot = EDITORIAL_SCOPE, .tool = 9u, .reply_kind = EDITORIAL_CALL_REPLY};
    posting_rights_order_expect(test, &call);
}

static void t_channels_refuses_the_removed_owner(ctest_t *test) {
    posting_rights_order_call call = {.slot = CHANNELS_SCOPE, .tool = 0u, .reply_kind = CHANNELS_CALL_REPLY};
    posting_rights_order_expect(test, &call);
}

static void t_assist_refuses_the_removed_owner(ctest_t *test) {
    posting_rights_order_call call = {.slot = ASSIST_SCOPE, .tool = 3u, .reply_kind = ASSIST_CALL_REPLY};
    posting_rights_order_expect(test, &call);
}

CTEST_SUITE("posting_rights_order",
            {"editorial_refuses_the_removed_owner", t_editorial_refuses_the_removed_owner},
            {"channels_refuses_the_removed_owner", t_channels_refuses_the_removed_owner},
            {"assist_refuses_the_removed_owner", t_assist_refuses_the_removed_owner})
