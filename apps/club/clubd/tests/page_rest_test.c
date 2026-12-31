#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "apps/club/clubd/clubd_page.h"
#include "apps/club/clubd/clubd_page_desk.h"
#include "apps/club/clubd/tests/page_kit.h"
#include "ctest/ctest.h"

enum { REST_CALLS = 30, REST_SMALL_CALLS = 70, REST_LOOKS = 10, REST_LOOKERS = 4 };
enum { REST_GAP_MS = 5200, REST_STUCK = 12, REST_SLOW_MS = 40, REST_EVERY_MS = 60000 };

static root_config rest_root;
static root_club_page rest_page;
static uint32_t rest_steps;

typedef struct rest_kind {
    uint32_t looks;
    uint16_t status;
    uint8_t reserved[2];
} rest_kind;

static const char rest_small[] = "/look?at=/menu&wide=412&line=38";

static pageserve_step rest_step_fails(void *context, core_buf_t *lines) {
    (void)context;
    core_buf_put_char(lines, 'x');
    rest_steps++;
    return PAGESERVE_FAILED;
}

static pageserve_step rest_step_never_ends(void *context, core_buf_t *lines) {
    (void)context;
    (void)lines;
    rest_steps++;
    hostsim_advance(&clubd_kit_sim, REST_SLOW_MS);
    return PAGESERVE_MORE;
}

static const pageserve_asks_ops rest_fails_ops = {
    .person = clubd_page_person, .begin = clubd_page_begin, .step = rest_step_fails,
    .drop = clubd_page_drop, .page_name = clubd_page_name, .slowest_read = clubd_page_slowest};

static const pageserve_asks_ops rest_never_ops = {
    .person = clubd_page_person, .begin = clubd_page_begin, .step = rest_step_never_ends,
    .drop = clubd_page_drop, .page_name = clubd_page_name, .slowest_read = clubd_page_slowest};

static bool rest_started(const pageserve_asks_ops *ops, const char *more) {
    rest_root = clubd_root_config;
    rest_page = clubd_app_page;
    rest_steps = 0;
    if (ops != NULL) rest_page.asks.ops = ops;
    rest_root.club_page = &rest_page;
    return page_kit_start_root(&rest_root, more) && page_kit_club();
}

static uint32_t rest_call(void) {
    hostsim_request request = {.token = hostsim_token("caller02"), .body = core_str_from_cstr(
        "{\"jsonrpc\":\"2.0\",\"id\":9,\"method\":\"tools/call\",\"params\":{\"name\":\"shifts\",\"arguments\":{\"action\":\"mine\"}}}")};
    return hostsim_post(&clubd_kit_sim, hostsim_now(&clubd_kit_sim), &request);
}

static uint32_t rest_answered(uint32_t looks, uint16_t status) {
    uint32_t found = 0;
    for (uint32_t client = 1; client <= looks; client++) found += clubd_kit_status_of(client) == status ? 1u : 0u;
    return found;
}

static uint32_t rest_round(const char *target, uint32_t first, rest_kind kind) {
    static const char *const tokens[REST_LOOKERS] = {"page01", "page02", "page03", "page04"};
    uint32_t answered;
    clubd_kit_sim.client_count = 0;
    for (uint32_t look = 0; look < kind.looks; look++) (void)page_kit_ask(target, tokens[(first + look) % REST_LOOKERS]);
    answered = rest_call();
    if (hostsim_run_for(&clubd_kit_sim, REST_GAP_MS) != HOSTSIM_RUNNING) return 0;
    if (!clubd_kit_answer_has(answered, "Masks and Mirrors")) return 0;
    return 1u + rest_answered(kind.looks, kind.status);
}

static void rest_calls(ctest_t *test, const char *target, uint32_t calls, rest_kind kind) {
    for (uint32_t call = 0; call < calls; call++) CHECK_EQ_U64(test, rest_round(target, call * kind.looks, kind), kind.looks + 1u);
}

static void rest_run(ctest_t *test, uint32_t looks, uint16_t status, page_kit_record *record) {
    rest_calls(test, page_kit_first, REST_CALLS, (rest_kind){.looks = looks, .status = status});
    CHECK(test, page_kit_stop(record));
}

static void rest_run_at(ctest_t *test, const char *target, uint32_t looks, page_kit_record *record) {
    const uint32_t calls = target == rest_small ? REST_SMALL_CALLS : REST_CALLS;
    CHECK(test, rest_started(NULL, ""));
    rest_calls(test, target, calls, (rest_kind){.looks = looks, .status = 200});
    CHECK(test, page_kit_stop(record));
}

static void rest_check_same(ctest_t *test, const page_kit_record *with, const page_kit_record *without) {
    CHECK(test, without->log_bytes > 0 && without->state_count > 20);
    CHECK_EQ_MEM(test, with, sizeof *with, without, sizeof *without);
}

static void rest_check_looks(ctest_t *test, const char *target) {
    static page_kit_record without;
    static page_kit_record with;
    rest_run_at(test, target, 0, &without);
    rest_run_at(test, target, REST_LOOKS, &with);
    rest_check_same(test, &with, &without);
}

static void t_three_hundred_looks_leave_no_trace_and_hold_up_no_call(ctest_t *test) {
    rest_check_looks(test, page_kit_first);
}

static void t_seven_hundred_looks_at_a_small_page_leave_no_trace(ctest_t *test) {
    rest_check_looks(test, rest_small);
}

static void t_a_failing_page_leaves_no_trace_and_holds_up_no_call(ctest_t *test) {
    static page_kit_record without;
    static page_kit_record with;
    CHECK(test, rest_started(NULL, ""));
    rest_run(test, 0, 503, &without);
    CHECK(test, rest_started(&rest_fails_ops, ""));
    rest_run(test, REST_LOOKS, 503, &with);
    CHECK_EQ_U64(test, rest_steps, REST_CALLS * REST_LOOKS);
    rest_check_same(test, &with, &without);
}

static bool rest_stuck(void) {
    static const char half[] = "GET / HTTP/1.1\r\n";
    uint64_t now = hostsim_now(&clubd_kit_sim);
    for (uint32_t browser = 0; browser < REST_STUCK; browser++) {
        uint32_t client = hostsim_client_at(&clubd_kit_sim, now + (browser / 4u) * REST_EVERY_MS, half, sizeof half - 1u);
        if (!hostsim_client_pages(&clubd_kit_sim, client)) return false;
    }
    return page_kit_ask(page_kit_first, "page02") != 0;
}

static void t_a_stuck_page_is_given_up_and_the_calls_go_on(ctest_t *test) {
    CHECK(test, rest_started(&rest_never_ops, ""));
    for (uint32_t call = 0; call < 10; call++) {
        uint32_t answered;
        clubd_kit_sim.client_count = 0;
        CHECK(test, page_kit_ask(page_kit_first, "page02") != 0);
        answered = rest_call();
        CHECK_EQ_I64(test, hostsim_run_for(&clubd_kit_sim, 2 * REST_GAP_MS), HOSTSIM_RUNNING);
        CHECK_EQ_U64(test, clubd_kit_status_of(1), 503);
        CHECK(test, clubd_kit_answer_has(answered, "Masks and Mirrors"));
        CHECK(test, hostsim_client_of(&clubd_kit_sim, answered)->closed_ms <= hostsim_client_of(&clubd_kit_sim, answered)->arrive_ms + 1000);
    }
    CHECK_EQ_U64(test, page_kit_open(), 0);
    CHECK(test, clubd_kit_stopped());
}

static void t_a_post_goes_out_with_stuck_browsers_and_a_stuck_page(ctest_t *test) {
    CHECK(test, rest_started(&rest_never_ops, keys_kit_lines));
    CHECK(test, keys_kit_channel_ready());
    CHECK_EQ_U64(test, keys_kit_change("PUT", "", keys_kit_first), 200);
    CHECK(test, keys_kit_schedule_due(1));
    CHECK(test, rest_stuck());
    CHECK(test, keys_kit_finish_due());
    CHECK_EQ_U64(test, keys_kit_sent.posts, 1);
    CHECK(test, rest_steps > 0);
    CHECK(test, clubd_kit_stopped());
}

CTEST_SUITE("clubd_page_rest",
            {"three_hundred_looks_leave_no_trace_and_hold_up_no_call", t_three_hundred_looks_leave_no_trace_and_hold_up_no_call},
            {"seven_hundred_looks_at_a_small_page_leave_no_trace", t_seven_hundred_looks_at_a_small_page_leave_no_trace},
            {"a_failing_page_leaves_no_trace_and_holds_up_no_call", t_a_failing_page_leaves_no_trace_and_holds_up_no_call},
            {"a_stuck_page_is_given_up_and_the_calls_go_on", t_a_stuck_page_is_given_up_and_the_calls_go_on},
            {"a_post_goes_out_with_stuck_browsers_and_a_stuck_page",
             t_a_post_goes_out_with_stuck_browsers_and_a_stuck_page})
