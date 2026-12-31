#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/drv/pageserve/tests/pageserve_kit.h"

enum { OWN_RAW = 4096, OWN_CUT = 5, OWN_MINUTE_S = 60, OWN_SECOND_MS = 1000, OWN_TURNS = 40 };

typedef struct own_seat {
    pageserve_press_handle handle;
    uint32_t steps;
    uint32_t drops;
    char email[EDGETOKEN_EMAIL_BYTES + 1];
} own_seat;

typedef struct own_taker {
    own_seat seats[PAGESERVE_PRESS_PLACES];
    uint32_t waits[PAGESERVE_PRESS_PLACES];
    uint32_t begins;
    uint32_t strange_drops;
    bool crosses;
    bool old_ticket;
} own_taker;

static own_taker taker;
static char own_raw[OWN_RAW];
static const char OWN_BODY[] = "{\"yes\":\"00112233445566778899aabbccddeeff\"}";
static const char OWN_UNKNOWN[] = "{\"outcome\":\"unknown\"}";
static const char OWN_STILL[] = "{\"outcome\":\"busy\",\"words\":\"One moment, the first is still running.\"}";
static const char OWN_NO_SPACE[] = "{\"outcome\":\"busy\",\"words\":\"No press can be taken just now. Look at the page in a minute.\"}";

static bool own_begin(void *context, const pageserve_press *press) {
    own_taker *state = context;
    own_seat *seat = &state->seats[press->handle.place];
    memset(seat, 0, sizeof *seat);
    seat->handle = press->handle;
    if (press->email.len < sizeof seat->email) memcpy(seat->email, press->email.ptr, press->email.len);
    state->begins++;
    return true;
}

static pageserve_step own_step(void *context, const pageserve_press_handle *handle, pageserve_press_answer *answer) {
    own_taker *state = context;
    own_seat *seat = &state->seats[state->crosses ? 1u - handle->place : handle->place];
    seat->steps++;
    if (seat->steps <= state->waits[handle->place]) return PAGESERVE_WAITS;
    answer->handle = seat->handle;
    if (state->old_ticket) answer->handle.ticket--;
    core_buf_put_str(answer->text, core_str_from_cstr("{\"for\":\""));
    core_buf_put_str(answer->text, core_str_from_cstr(seat->email));
    core_buf_put_str(answer->text, core_str_from_cstr("\"}"));
    return PAGESERVE_DONE;
}

static void own_drop(void *context, const pageserve_press_handle *handle) {
    own_taker *state = context;
    own_seat *seat = &state->seats[handle->place];
    if (seat->handle.ticket != handle->ticket || seat->handle.person != handle->person) state->strange_drops++;
    seat->drops++;
}

static const pageserve_presses_ops own_press_ops = {.begin = own_begin, .step = own_step, .drop = own_drop};

static bool own_start(void) {
    memset(&taker, 0, sizeof taker);
    if (!pageserve_kit_start()) return false;
    pageserve_kit_driver.config.presses = (pageserve_presses){.context = &taker, .ops = &own_press_ops};
    return true;
}

static pageserve_kit_client *own_press(const char *token, size_t missing) {
    int32_t len = snprintf(own_raw, sizeof own_raw,
                           "POST /press HTTP/1.1\r\nHost: pages.example.org\r\nOrigin: https://pages.example.org\r\nSec-Fetch-Site: same-origin\r\n"
                           "Cf-Access-Jwt-Assertion: %s\r\nContent-Type: application/json\r\nContent-Length: %zu\r\n\r\n%s",
                           pageserve_kit_token(token), sizeof OWN_BODY - 1u, OWN_BODY);
    return len > 0 && (size_t)len < sizeof own_raw ? pageserve_kit_connect(own_raw, (size_t)len - missing) : NULL;
}

static void own_let_run(uint32_t rounds) {
    for (uint32_t round = 0; round < rounds; round++) {
        pageserve_kit_turns(2);
        pageserve_kit_wait(PAGESERVE_AGAIN_MS);
    }
}

static void own_check_both(ctest_t *test, uint32_t first_waits, uint32_t second_waits) {
    pageserve_kit_client *first;
    pageserve_kit_client *second;
    CHECK(test, own_start());
    taker.waits[0] = first_waits;
    taker.waits[1] = second_waits;
    first = own_press("page01", 0);
    second = own_press("page02", 0);
    own_let_run(OWN_TURNS);
    CHECK_EQ_U64(test, taker.begins, 2);
    CHECK_EQ_U64(test, pageserve_kit_status(first), 200);
    CHECK_EQ_U64(test, pageserve_kit_status(second), 200);
    CHECK(test, pageserve_kit_says(first, "caller01") && !pageserve_kit_says(first, "caller02"));
    CHECK(test, pageserve_kit_says(second, "caller02") && !pageserve_kit_says(second, "caller01"));
    CHECK(test, pageserve_kit_slots_clean());
}

static void t_everybody_gets_only_their_own_answer(ctest_t *test) {
    own_check_both(test, 3, 3);
    own_check_both(test, 1, 9);
    own_check_both(test, 9, 1);
}

static void t_one_gone_in_between_harms_nobody(ctest_t *test) {
    pageserve_kit_client *first;
    pageserve_kit_client *second;
    pageserve_kit_client *third;
    CHECK(test, own_start());
    taker.waits[0] = 6;
    taker.waits[1] = 12;
    first = own_press("page01", 0);
    second = own_press("page02", 0);
    own_let_run(3);
    first->gone = true;
    own_let_run(1);
    CHECK_EQ_U64(test, taker.seats[0].drops, 1);
    CHECK_EQ_U64(test, taker.seats[1].drops, 0);
    third = own_press("page03", 0);
    own_let_run(OWN_TURNS);
    CHECK_EQ_U64(test, taker.strange_drops, 0);
    CHECK(test, pageserve_kit_says(second, "caller02") && pageserve_kit_says(third, "caller03"));
    CHECK(test, !pageserve_kit_says(third, "caller01") && !pageserve_kit_says(second, "caller01"));
    CHECK_EQ_U64(test, first->out_len, 0);
}

static void own_check_strange(ctest_t *test, bool crosses, bool old_ticket) {
    pageserve_kit_client *first;
    pageserve_kit_client *second;
    CHECK(test, own_start());
    taker.crosses = crosses;
    taker.old_ticket = old_ticket;
    taker.waits[0] = 4;
    taker.waits[1] = 4;
    first = own_press("page01", 0);
    second = own_press("page02", 0);
    own_let_run(OWN_TURNS);
    CHECK(test, pageserve_kit_body_is(first, OWN_UNKNOWN) && pageserve_kit_body_is(second, OWN_UNKNOWN));
    CHECK(test, strstr(pageserve_kit_lines(), "a press got the answer of another one, and it was not sent") != NULL);
    CHECK(test, strstr(pageserve_kit_lines(), "caller0") == NULL);
    CHECK(test, pageserve_kit_slots_clean());
}

static void t_a_mixed_up_answer_is_never_sent(ctest_t *test) {
    own_check_strange(test, true, false);
    own_check_strange(test, false, true);
}

static void t_one_person_has_one_press_at_a_time(ctest_t *test) {
    pageserve_kit_client *half;
    pageserve_kit_client *again;
    CHECK(test, own_start());
    taker.waits[0] = 6;
    half = own_press("page01", OWN_CUT);
    pageserve_kit_turns(1);
    again = own_press("page01", 0);
    pageserve_kit_turns(2);
    CHECK_EQ_U64(test, pageserve_kit_status(again), 409);
    CHECK(test, pageserve_kit_body_is(again, OWN_STILL) && pageserve_kit_says(again, "\r\nRetry-After: 1\r\n"));
    CHECK(test, pageserve_kit_feed(half, OWN_BODY + sizeof OWN_BODY - 1u - OWN_CUT, OWN_CUT));
    own_let_run(2);
    again = own_press("page01", 0);
    pageserve_kit_turns(2);
    CHECK_EQ_U64(test, pageserve_kit_status(again), 409);
    own_let_run(OWN_TURNS);
    CHECK(test, pageserve_kit_says(half, "caller01"));
    CHECK_EQ_U64(test, taker.begins, 1);
    again = own_press("page01", 0);
    own_let_run(OWN_TURNS);
    CHECK_EQ_U64(test, pageserve_kit_status(again), 200);
}

static uint32_t own_other_person(void) {
    pageserve_kit_client *other = own_press("page02", 0);
    uint32_t status;
    if (other == NULL) return 0;
    pageserve_kit_turns(4);
    status = pageserve_kit_status(other);
    other->gone = true;
    pageserve_kit_turns(1);
    return status;
}

static void t_one_person_shuts_out_nobody(ctest_t *test) {
    uint32_t passed = 0;
    CHECK(test, own_start());
    for (uint32_t second = 0; second < OWN_MINUTE_S; second++) {
        if (second % 10u == 0) {
            (void)own_press("page01", OWN_CUT);
            (void)own_press("page01", OWN_CUT);
            pageserve_kit_turns(1);
        }
        passed += own_other_person() == 200 ? 1u : 0u;
        pageserve_kit_wait(OWN_SECOND_MS);
        pageserve_kit_turns(1);
        if (second % 10u == 9u) pageserve_kit_net_forget();
    }
    CHECK_EQ_U64(test, passed, OWN_MINUTE_S);
    CHECK_EQ_U64(test, taker.begins, OWN_MINUTE_S);
}

static void t_a_body_has_five_seconds_in_all(ctest_t *test) {
    pageserve_kit_client *slow;
    CHECK(test, own_start());
    slow = own_press("page01", OWN_CUT);
    pageserve_kit_turns(1);
    for (uint32_t second = 0; second < 4; second++) {
        pageserve_kit_wait(OWN_SECOND_MS);
        CHECK(test, pageserve_kit_feed(slow, OWN_BODY + sizeof OWN_BODY - 1u - OWN_CUT + second, 1));
        pageserve_kit_turns(1);
        CHECK(test, !slow->closed);
    }
    pageserve_kit_wait(OWN_SECOND_MS);
    pageserve_kit_turns(1);
    CHECK(test, slow->closed && slow->out_len == 0);
    CHECK_EQ_U64(test, own_other_person(), 200);
    CHECK_EQ_U64(test, taker.begins, 1);
}

static void t_little_space_takes_no_press(ctest_t *test) {
    pageserve_kit_client *whole;
    pageserve_kit_client *half;
    CHECK(test, own_start());
    pageserve_kit_low_space = true;
    whole = own_press("page01", 0);
    pageserve_kit_turns(3);
    CHECK_EQ_U64(test, pageserve_kit_status(whole), 503);
    CHECK(test, pageserve_kit_body_is(whole, OWN_NO_SPACE));
    CHECK_EQ_U64(test, pageserve_kit_told_target("/look?at=/&wide=412&line=38"), 200);
    pageserve_kit_low_space = false;
    half = own_press("page01", OWN_CUT);
    pageserve_kit_turns(1);
    pageserve_kit_low_space = true;
    CHECK(test, pageserve_kit_feed(half, OWN_BODY + sizeof OWN_BODY - 1u - OWN_CUT, OWN_CUT));
    pageserve_kit_turns(3);
    CHECK_EQ_U64(test, pageserve_kit_status(half), 503);
    CHECK(test, pageserve_kit_body_is(half, OWN_NO_SPACE));
    CHECK_EQ_U64(test, taker.begins, 0);
    pageserve_kit_low_space = false;
    CHECK_EQ_U64(test, own_other_person(), 200);
    CHECK_EQ_U64(test, taker.begins, 1);
}

static void t_a_typed_address_gets_405(ctest_t *test) {
    pageserve_kit_ask ask = pageserve_kit_get("/press");
    pageserve_kit_client *typed;
    CHECK(test, own_start());
    typed = pageserve_kit_send(&ask);
    pageserve_kit_turns(3);
    CHECK_EQ_U64(test, pageserve_kit_status(typed), 405);
    CHECK(test, pageserve_kit_says(typed, "\r\nAllow: POST\r\n"));
    CHECK_EQ_U64(test, taker.begins, 0);
}

CTEST_SUITE("pageserve_press_own",
            {"everybody_gets_only_their_own_answer", t_everybody_gets_only_their_own_answer},
            {"one_gone_in_between_harms_nobody", t_one_gone_in_between_harms_nobody},
            {"a_mixed_up_answer_is_never_sent", t_a_mixed_up_answer_is_never_sent},
            {"one_person_has_one_press_at_a_time", t_one_person_has_one_press_at_a_time},
            {"one_person_shuts_out_nobody", t_one_person_shuts_out_nobody},
            {"a_body_has_five_seconds_in_all", t_a_body_has_five_seconds_in_all},
            {"little_space_takes_no_press", t_little_space_takes_no_press},
            {"a_typed_address_gets_405", t_a_typed_address_gets_405})
