#include <string.h>

#include "ctest/ctest.h"
#include "lib/base/core/buf.h"
#include "lib/fmt/keybook/keybook.h"
#include "lib/mod/call/catalog/call_catalog.h"
#include "lib/view/rows/rows.h"
#include "systems/posting/shared/posting_keys/posting_keys.h"
#include "systems/posting/system/posting_system.h"
#include "systems/posting/system/tests/posting_bench.h"
#include "systems/venue/people/catalog/people_catalog.h"

enum { KEYS_SYS_BUFFER = 1024, KEYS_SYS_TEXT = 8192, KEYS_SYS_RUN = 8, KEYS_SYS_TOOL = 4 };

static const char KEYS_SYS_MARK[] = "7046831952:MarkedValueThatMustNeverBeSeenAbc";
static const char KEYS_SYS_OWNER[] = "owner@club.example";

static posting_bench keys_sys_bench;
static keybook keys_sys_book;
static _Alignas(8) unsigned char keys_sys_buffer[KEYS_SYS_BUFFER];
static char keys_sys_text[KEYS_SYS_TEXT];
static char keys_sys_before[KEYS_SYS_TEXT];
static uint64_t keys_sys_starts;

static bool posting_keys_sys_marked(const void *area, size_t area_bytes) {
    core_str_t whole = {.ptr = area, .len = area_bytes};
    for (size_t place = 0u; place + KEYS_SYS_RUN < sizeof KEYS_SYS_MARK; place++) {
        core_str_t run = {.ptr = KEYS_SYS_MARK + place, .len = KEYS_SYS_RUN};
        if (core_str_find(whole, run) != CORE_NPOS) return true;
    }
    return false;
}

static uint32_t posting_keys_sys_owner(const char *email) {
    return posting_key_owner(NULL, core_str_from_cstr(email));
}

static void posting_keys_sys_open(ctest_t *test) {
    static const uint8_t salt[KEYBOOK_SALT_BYTES] = {3u, 1u, 4u};
    evwire_report report;
    ev_started started = {.starts = 1u};
    keys_sys_starts = 1u;
    CHECK(test, posting_bench_open(&keys_sys_bench, EVWIRE_STRICT, &report));
    evplan_clear_states(&keys_sys_bench.plan, 0u);
    CHECK_EQ_I64(test, posting_bench_step(&keys_sys_bench, EV_KIND_STARTED, &started, sizeof started), EVSTEP_DONE);
    CHECK_EQ_I64(test, keybook_new(&keys_sys_book, salt), KEYBOOK_OK);
}

static void posting_keys_sys_person(ctest_t *test, uint32_t person, const char *email) {
    people_added added = {.person = person, .email_bytes = (uint16_t)strlen(email)};
    memcpy(keys_sys_buffer, &added, sizeof added);
    memcpy(keys_sys_buffer + sizeof added, email, strlen(email));
    CHECK_EQ_I64(test, posting_bench_routed(&keys_sys_bench, POSTING_FOREIGN_PEOPLE_ADDED, keys_sys_buffer,
                                            (uint32_t)(sizeof added + strlen(email))), EVSTEP_DONE);
}

static void posting_keys_sys_seed(ctest_t *test) {
    people_owners_seeded seeded = {.count = 1u, .email_1_bytes = sizeof KEYS_SYS_OWNER - 1u};
    memcpy(keys_sys_buffer, &seeded, sizeof seeded);
    memcpy(keys_sys_buffer + sizeof seeded, KEYS_SYS_OWNER, sizeof KEYS_SYS_OWNER - 1u);
    CHECK_EQ_I64(test, posting_bench_routed(&keys_sys_bench, POSTING_FOREIGN_PEOPLE_OWNERS_SEEDED, keys_sys_buffer,
                                            (uint32_t)(sizeof seeded + sizeof KEYS_SYS_OWNER - 1u)), EVSTEP_DONE);
}

static void posting_keys_sys_page(ctest_t *test, const char *address) {
    channels_key_page page = {.address_bytes = (uint16_t)strlen(address)};
    memcpy(keys_sys_buffer, &page, sizeof page);
    memcpy(keys_sys_buffer + sizeof page, address, strlen(address));
    CHECK_EQ_I64(test, posting_bench_step(&keys_sys_bench, CHANNELS_KEY_PAGE, keys_sys_buffer,
                                          (uint32_t)(sizeof page + strlen(address))), EVSTEP_DONE);
}

static void posting_keys_sys_tell(ctest_t *test, uint8_t action) {
    keybook_fact fact;
    channels_key_changed event = {.key = 1u, .action = action, .person = 1u};
    CHECK_EQ_I64(test, keybook_facts(&keys_sys_book, core_str_from_cstr(posting_keys_rules[0].name), &fact),
                 KEYBOOK_OK);
    event.at_utc = (int64_t)fact.seconds;
    event.change = (uint32_t)fact.change;
    event.is_set = fact.set ? 1u : 0u;
    event.has_previous = fact.has_previous ? 1u : 0u;
    memcpy(event.fingerprint, fact.fingerprint, sizeof event.fingerprint);
    CHECK(test, channels_key_changed_valid(&event));
    CHECK_EQ_I64(test, posting_bench_step(&keys_sys_bench, CHANNELS_KEY_CHANGED, &event, sizeof event), EVSTEP_DONE);
}

static uint8_t posting_keys_sys_ask(ctest_t *test, uint32_t person, const char *args) {
    call_request request = {.ticket = {.conn = 77u, .person = person, .tool = KEYS_SYS_TOOL, .caller = 1u},
                            .starts = keys_sys_starts, .address = {.system = 1u, .slot = CHANNELS_SCOPE},
                            .args_bytes = (uint32_t)strlen(args)};
    const posting_bench_record *record;
    call_reply reply;
    core_buf_t text;
    memcpy(keys_sys_buffer, &request, sizeof request);
    memcpy(keys_sys_buffer + sizeof request, args, strlen(args));
    CHECK_EQ_I64(test, posting_bench_routed(&keys_sys_bench, POSTING_FOREIGN_CALL_REQUEST_7, keys_sys_buffer,
                                            (uint32_t)(sizeof request + strlen(args))), EVSTEP_DONE);
    CHECK_EQ_U64(test, posting_bench_count_kind(&keys_sys_bench, CHANNELS_CALL_REPLY), 1);
    CHECK_EQ_U64(test, posting_bench_count_kind(&keys_sys_bench, CHANNELS_SETUP_AUDITED), 1);
    record = posting_bench_first_kind(&keys_sys_bench, CHANNELS_CALL_REPLY);
    CHECK(test, record != NULL);
    if (record == NULL) return UINT8_MAX;
    memcpy(&reply, record->payload, sizeof reply);
    (void)core_buf_init(&text, keys_sys_text, sizeof keys_sys_text);
    CHECK_EQ_I64(test, rows_render(record->payload + sizeof reply, record->head.len - (uint32_t)sizeof reply, &text),
                 ROWS_RENDERED);
    return reply.is_error;
}

static void posting_keys_sys_fill(ctest_t *test) {
    keybook_by who = {.person = 1u, .seconds = 1800000060u, .source = KEYBOOK_SOURCE_PERSON};
    core_str_t name = core_str_from_cstr(posting_keys_rules[0].name);
    posting_keys_sys_open(test);
    posting_keys_sys_person(test, 1u, KEYS_SYS_OWNER);
    posting_keys_sys_person(test, 2u, "staff@club.example");
    posting_keys_sys_seed(test);
    posting_keys_sys_page(test, "https://keys.club.example/keys");
    CHECK_EQ_I64(test, keybook_set(&keys_sys_book, name, core_str_from_cstr(KEYS_SYS_MARK), &who), KEYBOOK_OK);
    posting_keys_sys_tell(test, CHANNELS_KEY_SET);
}

static void t_posting_keys_sys_an_owner_sees_the_list_and_staff_do_not(ctest_t *test) {
    posting_keys_sys_fill(test);
    CHECK_EQ_U64(test, posting_keys_sys_ask(test, 1u, "{}"), 0);
    CHECK(test, strstr(keys_sys_text, "1 Telegram, Bot token, test: set by person 1 on 2027-01-15 08:01 UTC;") != NULL);
    CHECK(test, strstr(keys_sys_text, "2 Telegram, Bot token, live: not set.\n") != NULL);
    CHECK(test, strstr(keys_sys_text, "Page to enter keys: https://keys.club.example/keys\n") != NULL);
    CHECK_EQ_U64(test, posting_keys_sys_ask(test, 2u, "{}"), 1);
    CHECK(test, strstr(keys_sys_text, "Telegram") == NULL);
}

static void t_posting_keys_sys_a_driver_reads_owner_change_and_page(ctest_t *test) {
    core_str_t page;
    posting_keys_sys_open(test);
    CHECK_EQ_U64(test, posting_keys_sys_owner(KEYS_SYS_OWNER), 0);
    CHECK_EQ_U64(test, posting_key_change(NULL, 1u), 0);
    CHECK_EQ_U64(test, posting_key_page(NULL).len, 0);
    posting_keys_sys_fill(test);
    CHECK_EQ_U64(test, posting_keys_sys_owner("Owner@Club.EXAMPLE"), 1);
    CHECK_EQ_U64(test, posting_keys_sys_owner("staff@club.example"), 0);
    CHECK_EQ_U64(test, posting_key_change(NULL, 1u), 1);
    CHECK_EQ_U64(test, posting_key_change(NULL, 2u), 0);
    CHECK_EQ_U64(test, posting_key_change(NULL, 99u), 0);
    page = posting_key_page(NULL);
    CHECK_EQ_MEM(test, page.ptr, page.len, "https://keys.club.example/keys", 30);
}

static void t_posting_keys_sys_two_replays_give_the_same_state_and_answer(ctest_t *test) {
    posting_keys_sys_fill(test);
    posting_keys_sys_tell(test, CHANNELS_KEY_SET);
    CHECK_EQ_U64(test, posting_keys_sys_ask(test, 1u, "{}"), 0);
    memcpy(keys_sys_before, keys_sys_text, sizeof keys_sys_before);
    for (uint32_t round = 0u; round < 2u; round++) {
        CHECK(test, posting_bench_restart(&keys_sys_bench));
        keys_sys_starts = 3u + round;
        CHECK_EQ_U64(test, posting_key_change(NULL, 1u), 1);
        CHECK_EQ_U64(test, posting_keys_sys_owner(KEYS_SYS_OWNER), 1);
        CHECK_EQ_U64(test, posting_keys_sys_ask(test, 1u, "{}"), 0);
        CHECK_EQ_STR(test, keys_sys_text, keys_sys_before);
    }
}

static void t_posting_keys_sys_a_marked_value_is_in_no_answer_and_not_in_the_log(ctest_t *test) {
    keybook_by who = {.person = 1u, .seconds = 1800000120u, .source = KEYBOOK_SOURCE_PERSON};
    posting_keys_sys_fill(test);
    CHECK(test, posting_keys_sys_marked(&keys_sys_book, sizeof keys_sys_book));
    CHECK_EQ_U64(test, posting_keys_sys_ask(test, 1u, "{}"), 0);
    CHECK(test, !posting_keys_sys_marked(keys_sys_text, sizeof keys_sys_text));
    CHECK_EQ_I64(test, keybook_remove(&keys_sys_book, core_str_from_cstr(posting_keys_rules[0].name), &who),
                 KEYBOOK_OK);
    posting_keys_sys_tell(test, CHANNELS_KEY_REMOVED);
    CHECK_EQ_U64(test, posting_keys_sys_ask(test, 1u, "{}"), 0);
    CHECK(test, !posting_keys_sys_marked(keys_sys_text, sizeof keys_sys_text));
    CHECK(test, keys_sys_bench.area.used > 0u);
    CHECK(test, !posting_keys_sys_marked(keys_sys_bench.area.bytes, keys_sys_bench.area.used));
}

CTEST_SUITE("posting_keys_system",
            {"an_owner_sees_the_list_and_staff_do_not", t_posting_keys_sys_an_owner_sees_the_list_and_staff_do_not},
            {"a_driver_reads_owner_change_and_page", t_posting_keys_sys_a_driver_reads_owner_change_and_page},
            {"two_replays_give_the_same_state_and_answer",
             t_posting_keys_sys_two_replays_give_the_same_state_and_answer},
            {"a_marked_value_is_in_no_answer_and_not_in_the_log",
             t_posting_keys_sys_a_marked_value_is_in_no_answer_and_not_in_the_log})
