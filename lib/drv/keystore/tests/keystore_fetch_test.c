#include <string.h>

#include "ctest/ctest.h"
#include "lib/drv/keystore/tests/kit.h"

static const char bot[] = "MADE_UP_BOT";
static const char host_one[] = "one.example";

typedef struct fault_case {
    made_kind place;
    made_fault fault;
    keystore_rc wanted;
} fault_case;

static uint32_t asked_in_all(void) {
    return kit_made.asked[MADE_SEAL] + kit_made.asked[MADE_LOGIN] + kit_made.asked[MADE_VERSION] + kit_made.asked[MADE_VALUE];
}

static uint64_t now(void) { return kit_config().mono.ops->now_ms(&kit_clock); }

static void t_a_good_store_gives_the_value(ctest_t *test) {
    CHECK(test, kit_start());
    CHECK_EQ_I64(test, kit_fetch(bot, host_one), KEYSTORE_OK);
    CHECK(test, core_str_eq(kit_fetched(), core_str_from_cstr(kit_value_one)));
    CHECK_EQ_U64(test, kit_made.asked[MADE_LOGIN], 1);
    CHECK_EQ_U64(test, kit_made.asked[MADE_VALUE], 1);
    CHECK_EQ_U64(test, asked_in_all(), 2);
    CHECK_EQ_U64(test, kit_made.open, 0);
    CHECK_EQ_U64(test, kit_made.bad_asks, 0);
}

static void t_every_fetch_asks_the_store_anew(ctest_t *test) {
    CHECK(test, kit_start());
    CHECK_EQ_I64(test, kit_fetch(bot, host_one), KEYSTORE_OK);
    kit_made.entries[KIT_KEY_ONE].value = kit_value_two;
    CHECK_EQ_I64(test, kit_fetch(bot, host_one), KEYSTORE_OK);
    CHECK(test, core_str_eq(kit_fetched(), core_str_from_cstr(kit_value_two)));
    CHECK_EQ_U64(test, kit_made.asked[MADE_LOGIN], 2);
}

static void t_a_locked_store_says_so_at_once(ctest_t *test) {
    CHECK(test, kit_start());
    kit_made.sealed = true;
    CHECK_EQ_I64(test, kit_fetch(bot, host_one), KEYSTORE_LOCKED);
    CHECK_EQ_U64(test, kit_made.asked[MADE_SEAL], 1);
    CHECK_EQ_U64(test, kit_fetched().len, 0);
    CHECK(test, now() < 1050);
}

static void t_a_503_of_an_open_store_is_not_locked(ctest_t *test) {
    CHECK(test, kit_start());
    kit_made.fault_at = MADE_LOGIN;
    kit_made.fault = MADE_ANSWERS_503;
    CHECK_EQ_I64(test, kit_fetch(bot, host_one), KEYSTORE_BAD_ANSWER);
    CHECK_EQ_U64(test, kit_made.asked[MADE_SEAL], 1);
}

static void t_what_is_not_there_is_absent(ctest_t *test) {
    CHECK(test, kit_start());
    kit_made.entries[KIT_KEY_ONE].there = false;
    CHECK_EQ_I64(test, kit_fetch(bot, host_one), KEYSTORE_ABSENT);
    CHECK_EQ_I64(test, kit_fetch("MADE_UP_LONG", "two.example"), KEYSTORE_ABSENT);
    kit_made.entries[KIT_KEY_TWO].deleted = true;
    CHECK_EQ_I64(test, kit_fetch("MADE_UP_BOT_TEST", host_one), KEYSTORE_ABSENT);
}

static void t_a_value_of_another_form_is_absent(ctest_t *test) {
    CHECK(test, kit_start());
    kit_made.entries[KIT_KEY_ONE].value = "123456:made-up-value-one-made-up-value-one ";
    CHECK_EQ_I64(test, kit_fetch(bot, host_one), KEYSTORE_ABSENT);
    CHECK_EQ_U64(test, kit_fetched().len, 0);
}

static void t_a_name_without_its_host_is_never_asked_for(ctest_t *test) {
    CHECK(test, kit_start());
    CHECK_EQ_I64(test, kit_fetch(bot, "two.example"), KEYSTORE_ABSENT);
    CHECK_EQ_I64(test, kit_fetch(bot, "one.example.evil"), KEYSTORE_ABSENT);
    CHECK_EQ_I64(test, kit_fetch("ANOTHER", host_one), KEYSTORE_ABSENT);
    CHECK_EQ_I64(test, kit_fetch(bot, ""), KEYSTORE_ABSENT);
    CHECK_EQ_U64(test, asked_in_all(), 0);
}

static void t_a_refused_sign_in_or_name_is_refused(ctest_t *test) {
    CHECK(test, kit_start());
    kit_made.refuses_login = true;
    CHECK_EQ_I64(test, kit_fetch(bot, host_one), KEYSTORE_REFUSED);
    kit_made.refuses_login = false;
    kit_made.entries[KIT_KEY_ONE].refused = true;
    CHECK_EQ_I64(test, kit_fetch(bot, host_one), KEYSTORE_REFUSED);
}

static void t_each_fault_has_its_outcome(ctest_t *test) {
    static const fault_case cases[] = {
        {MADE_LOGIN, MADE_SILENT, KEYSTORE_UNREACHABLE},     {MADE_VALUE, MADE_SILENT, KEYSTORE_UNREACHABLE},
        {MADE_LOGIN, MADE_CUT_HEAD, KEYSTORE_BAD_ANSWER},    {MADE_VALUE, MADE_CUT_HEAD, KEYSTORE_BAD_ANSWER},
        {MADE_LOGIN, MADE_CUT_BODY, KEYSTORE_BAD_ANSWER},    {MADE_VALUE, MADE_CUT_BODY, KEYSTORE_BAD_ANSWER},
        {MADE_LOGIN, MADE_CLOSED, KEYSTORE_BAD_ANSWER},      {MADE_VALUE, MADE_CLOSED, KEYSTORE_BAD_ANSWER},
        {MADE_LOGIN, MADE_TOO_LONG, KEYSTORE_BAD_ANSWER},    {MADE_VALUE, MADE_TOO_LONG, KEYSTORE_BAD_ANSWER},
        {MADE_LOGIN, MADE_NOT_JSON, KEYSTORE_BAD_ANSWER},    {MADE_VALUE, MADE_NOT_JSON, KEYSTORE_BAD_ANSWER},
        {MADE_LOGIN, MADE_NOT_HTTP, KEYSTORE_BAD_ANSWER},    {MADE_VALUE, MADE_NOT_HTTP, KEYSTORE_BAD_ANSWER},
        {MADE_LOGIN, MADE_FAILS_500, KEYSTORE_BAD_ANSWER},   {MADE_VALUE, MADE_FAILS_500, KEYSTORE_BAD_ANSWER},
        {MADE_LOGIN, MADE_REFUSES_403, KEYSTORE_REFUSED},    {MADE_VALUE, MADE_REFUSES_403, KEYSTORE_REFUSED},
        {MADE_LOGIN, MADE_READ_BREAKS, KEYSTORE_UNREACHABLE}, {MADE_VALUE, MADE_READ_BREAKS, KEYSTORE_UNREACHABLE},
        {MADE_VALUE, MADE_ANSWERS_503, KEYSTORE_BAD_ANSWER}};
    for (size_t index = 0; index < sizeof cases / sizeof cases[0]; index++) {
        CHECK(test, kit_start());
        kit_made.fault_at = cases[index].place;
        kit_made.fault = cases[index].fault;
        CHECK_EQ_I64(test, kit_fetch(bot, host_one), cases[index].wanted);
        CHECK_EQ_U64(test, kit_fetched().len, 0);
        CHECK_EQ_U64(test, kit_made.open, 0);
    }
}

static void t_nobody_there_is_unreachable(ctest_t *test) {
    CHECK(test, kit_start());
    kit_made.down = true;
    CHECK_EQ_I64(test, kit_fetch(bot, host_one), KEYSTORE_UNREACHABLE);
    CHECK_EQ_U64(test, kit_made.open, 0);
}

static void t_an_answer_in_small_pieces_is_the_same(ctest_t *test) {
    for (uint32_t piece = 1; piece < 40; piece += 6) {
        CHECK(test, kit_start());
        kit_made.piece = piece;
        kit_made.naps = piece / 6u % 3u;
        CHECK_EQ_I64(test, kit_fetch(bot, host_one), KEYSTORE_OK);
        CHECK(test, core_str_eq(kit_fetched(), core_str_from_cstr(kit_value_one)));
    }
}

static void t_a_silent_store_holds_the_loop_no_longer_than_the_limit(ctest_t *test) {
    CHECK(test, kit_start());
    uint64_t began = now();
    kit_made.fault_at = MADE_VALUE;
    kit_made.fault = MADE_SILENT;
    CHECK_EQ_I64(test, kit_fetch(bot, host_one), KEYSTORE_UNREACHABLE);
    CHECK_EQ_U64(test, now() - began, KEYSTORE_LIMIT_MS);
}

static void t_a_store_that_drips_is_cut_at_the_limit(ctest_t *test) {
    CHECK(test, kit_start());
    uint64_t began = now();
    kit_made.fault_at = MADE_LOGIN;
    kit_made.fault = MADE_DRIPS;
    CHECK_EQ_I64(test, kit_fetch(bot, host_one), KEYSTORE_UNREACHABLE);
    CHECK(test, now() - began >= KEYSTORE_LIMIT_MS && now() - began < KEYSTORE_LIMIT_MS + 50);
}

static void t_a_store_that_never_pauses_is_cut_at_the_limit(ctest_t *test) {
    CHECK(test, kit_start());
    uint64_t began = now();
    kit_made.fault_at = MADE_LOGIN;
    kit_made.fault = MADE_TRICKLES;
    CHECK_EQ_I64(test, kit_fetch(bot, host_one), KEYSTORE_UNREACHABLE);
    CHECK(test, now() - began >= KEYSTORE_LIMIT_MS && now() - began < KEYSTORE_LIMIT_MS + 50);
    CHECK_EQ_U64(test, kit_made.open, 0);
}

static void t_a_buffer_that_is_too_small_gets_nothing(ctest_t *test) {
    char bytes[16];
    core_buf_t small;
    keystore_ask ask = {.name = core_str_from_cstr(bot), .host = core_str_from_cstr(host_one)};
    CHECK(test, kit_start());
    CHECK(test, core_buf_init(&small, bytes, sizeof bytes));
    CHECK_EQ_I64(test, keystore_fetch(&kit_keystore, &ask, &small), KEYSTORE_BAD_ANSWER);
    CHECK_EQ_U64(test, core_buf_len(&small), 0);
}

static void t_after_silence_the_next_fetches_do_not_wait(ctest_t *test) {
    CHECK(test, kit_start());
    kit_made.fault_at = MADE_LOGIN;
    kit_made.fault = MADE_SILENT;
    CHECK_EQ_I64(test, kit_fetch(bot, host_one), KEYSTORE_UNREACHABLE);
    uint64_t began = now();
    uint32_t asked = asked_in_all();
    for (uint32_t round = 0; round < 8; round++) CHECK_EQ_I64(test, kit_fetch(bot, host_one), KEYSTORE_UNREACHABLE);
    CHECK_EQ_U64(test, now(), began);
    CHECK_EQ_U64(test, asked_in_all(), asked);
    kit_made.fault = MADE_WELL;
    simclock_advance(&kit_clock, KEYSTORE_REST_MS);
    CHECK_EQ_I64(test, kit_fetch(bot, host_one), KEYSTORE_OK);
}

CTEST_SUITE("keystore_fetch",
            {"a_good_store_gives_the_value", t_a_good_store_gives_the_value},
            {"every_fetch_asks_the_store_anew", t_every_fetch_asks_the_store_anew},
            {"a_locked_store_says_so_at_once", t_a_locked_store_says_so_at_once},
            {"a_503_of_an_open_store_is_not_locked", t_a_503_of_an_open_store_is_not_locked},
            {"what_is_not_there_is_absent", t_what_is_not_there_is_absent},
            {"a_value_of_another_form_is_absent", t_a_value_of_another_form_is_absent},
            {"a_name_without_its_host_is_never_asked_for", t_a_name_without_its_host_is_never_asked_for},
            {"a_refused_sign_in_or_name_is_refused", t_a_refused_sign_in_or_name_is_refused},
            {"each_fault_has_its_outcome", t_each_fault_has_its_outcome},
            {"nobody_there_is_unreachable", t_nobody_there_is_unreachable},
            {"an_answer_in_small_pieces_is_the_same", t_an_answer_in_small_pieces_is_the_same},
            {"a_silent_store_holds_the_loop_no_longer_than_the_limit", t_a_silent_store_holds_the_loop_no_longer_than_the_limit},
            {"a_store_that_drips_is_cut_at_the_limit", t_a_store_that_drips_is_cut_at_the_limit},
            {"a_store_that_never_pauses_is_cut_at_the_limit", t_a_store_that_never_pauses_is_cut_at_the_limit},
            {"a_buffer_that_is_too_small_gets_nothing", t_a_buffer_that_is_too_small_gets_nothing},
            {"after_silence_the_next_fetches_do_not_wait", t_after_silence_the_next_fetches_do_not_wait})
