#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/inbox/system/inbox_system.h"
#include "systems/inbox/system/tests/inbox_bench.h"

static inbox_bench rights_bench;
static evwire_report rights_report;
static char rights_reply[1024];

static const char *const RIGHTS_OWNER = "first@venue-example.test";
static const char *const RIGHTS_LEAVER = "second@venue-example.test";

static void inbox_rights_order_open(ctest_t *test) {
    CHECK(test, inbox_bench_open(&rights_bench, EVWIRE_STRICT, &rights_report));
    CHECK(test, inbox_bench_start(&rights_bench));
    CHECK(test, inbox_bench_seed_owners(&rights_bench, RIGHTS_OWNER, RIGHTS_LEAVER));
    CHECK(test, inbox_bench_add_person(&rights_bench, 1, "Invented One", RIGHTS_OWNER));
    CHECK(test, inbox_bench_enable_sources(&rights_bench));
    simclock_wall_set(&rights_bench.clock, INBOX_BENCH_START_UTC + INT64_C(1576800000), 0u);
    CHECK(test, inbox_bench_add_person(&rights_bench, 2, "Invented Two", RIGHTS_LEAVER));
    simclock_wall_set(&rights_bench.clock, INBOX_BENCH_START_UTC, 0u);
    CHECK(test, inbox_bench_remove_person(&rights_bench, 2));
}

static void inbox_rights_order_settings(ctest_t *test, uint32_t person, call_reply *fixed) {
    inbox_bench_mail_req req = {.caller = 1, .person = person, .tool = 11, .args_json = "{}"};
    CHECK(test, inbox_bench_mail_call(&rights_bench, &req));
    CHECK(test, inbox_bench_last_call_reply(&rights_bench, fixed, rights_reply, sizeof rights_reply));
}

static void inbox_rights_order_sources(ctest_t *test, uint32_t person, call_reply *fixed) {
    inbox_bench_mail_req req = {.caller = 1, .person = person, .tool = 2, .args_json = "{}"};
    CHECK(test, inbox_bench_sources_call(&rights_bench, &req));
    CHECK(test, inbox_bench_last_sources_reply(&rights_bench, fixed, rights_reply, sizeof rights_reply));
}

static void t_mail_setup_refuses_the_removed_owner(ctest_t *test) {
    call_reply fixed;
    inbox_rights_order_open(test);
    inbox_rights_order_settings(test, 1, &fixed);
    CHECK_EQ_U64(test, fixed.is_error, 0);
    inbox_rights_order_settings(test, 2, &fixed);
    CHECK_EQ_U64(test, fixed.is_error, 1);
    CHECK_EQ_STR(test, rights_reply, "Refused: caller not permitted.\n");
}

static void t_sources_setup_refuses_the_removed_owner(ctest_t *test) {
    call_reply fixed;
    inbox_rights_order_open(test);
    inbox_rights_order_sources(test, 1, &fixed);
    CHECK_EQ_U64(test, fixed.is_error, 0);
    inbox_rights_order_sources(test, 2, &fixed);
    CHECK_EQ_U64(test, fixed.is_error, 1);
    CHECK_EQ_STR(test, rights_reply, "Refused: caller not permitted.\n");
}

CTEST_SUITE("inbox_rights_order",
            {"mail_setup_refuses_the_removed_owner", t_mail_setup_refuses_the_removed_owner},
            {"sources_setup_refuses_the_removed_owner", t_sources_setup_refuses_the_removed_owner})
