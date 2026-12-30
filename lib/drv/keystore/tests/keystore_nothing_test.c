#include <string.h>

#include "ctest/ctest.h"
#include "lib/drv/keystore/tests/kit.h"

enum { PROBE_BYTES = 384, PROBE_DEPTH = 24, RUN = 8, LOOK_ROUNDS = 20 };

static const char *const secrets_made[] = {kit_value_one, kit_value_two, made_token, made_secret, made_role};
enum { SECRETS = sizeof secrets_made / sizeof secrets_made[0] };
static const char *probe_needle;

const char *__asan_default_options(void);

const char *__asan_default_options(void) { return "detect_stack_use_after_return=0"; }

static bool area_holds(const volatile unsigned char *area) {
    size_t len = strlen(probe_needle);
    for (size_t start = 0; start + RUN <= len; start++) {
        for (size_t offset = 0; offset + RUN <= PROBE_BYTES; offset++) {
            size_t matched = 0;
            while (matched < RUN && area[offset + matched] == (unsigned char)probe_needle[start + matched]) matched++;
            if (matched == RUN) return true;
        }
    }
    return false;
}

static bool probe_level(uint32_t depth);

static bool (*volatile probe_next)(uint32_t depth) = probe_level;

static bool probe_level(uint32_t depth) {
    volatile unsigned char area[PROBE_BYTES];
    bool deeper = depth + 1u < PROBE_DEPTH ? probe_next(depth + 1u) : false;
    if (probe_needle == NULL) {
        for (size_t index = 0; index < PROBE_BYTES; index++) area[index] = 0;
        return deeper;
    }
    return area_holds(area) || deeper;
}

static void scrub(void) {
    probe_needle = NULL;
    (void)probe_next(0);
}

static bool stack_holds(const char *text) {
    probe_needle = text;
    return probe_next(0);
}

static bool driver_holds_run(const char *text) {
    char part[RUN + 1] = {0};
    for (size_t start = 0; start + RUN <= strlen(text); start++) {
        memcpy(part, text + start, RUN);
        if (keystore_kit_driver_holds(part)) return true;
    }
    return false;
}

static bool left_in_driver(void) {
    for (size_t index = 0; index < SECRETS; index++) {
        if (driver_holds_run(secrets_made[index])) return true;
    }
    return false;
}

static bool left_on_stack(void) {
    for (size_t index = 0; index < SECRETS; index++) {
        if (stack_holds(secrets_made[index])) return true;
    }
    return false;
}

static void check_nothing(ctest_t *test) {
    CHECK(test, !left_on_stack());
    CHECK(test, !left_in_driver());
    CHECK(test, !kit_logged("made-up-"));
}

static void t_the_search_finds_what_is_there(ctest_t *test) {
    CHECK(test, keystore_kit_start());
    CHECK(test, !left_in_driver());
    memcpy(kit_keystore.wire.piece + 100, kit_value_one + 9, RUN);
    CHECK(test, left_in_driver());
    memset(kit_keystore.wire.piece, 0, sizeof kit_keystore.wire.piece);
    kit_keystore.wire.body.scratch[0] = 'x';
    memcpy(kit_keystore.token, made_token, sizeof made_token);
    CHECK(test, left_in_driver());
}

static void t_nothing_is_left(ctest_t *test) {
    for (uint32_t place = MADE_LOGIN; place < MADE_KINDS; place += MADE_VALUE - MADE_LOGIN) {
        for (uint32_t fault = 0; fault < MADE_FAULTS; fault++) {
            CHECK(test, keystore_kit_start());
            kit_made.fault_at = (made_kind)place;
            kit_made.fault = (made_fault)fault;
            scrub();
            (void)kit_fetch("MADE_UP_BOT", "one.example");
            kit_forget_fetched();
            check_nothing(test);
        }
    }
}

static void t_nothing_is_left_when_locked_absent_or_refused(ctest_t *test) {
    CHECK(test, keystore_kit_start());
    kit_made.entries[KIT_KEY_ONE].there = false;
    kit_made.entries[KIT_KEY_TWO].refused = true;
    CHECK_EQ_I64(test, kit_fetch("MADE_UP_BOT", "one.example"), KEYSTORE_ABSENT);
    check_nothing(test);
    CHECK_EQ_I64(test, kit_fetch("MADE_UP_BOT_TEST", "one.example"), KEYSTORE_REFUSED);
    check_nothing(test);
    kit_made.refuses_login = true;
    CHECK_EQ_I64(test, kit_fetch("MADE_UP_BOT", "one.example"), KEYSTORE_REFUSED);
    check_nothing(test);
    kit_made.sealed = true;
    CHECK_EQ_I64(test, kit_fetch("MADE_UP_BOT", "one.example"), KEYSTORE_LOCKED);
    check_nothing(test);
}

static void t_nothing_is_left_after_a_look(ctest_t *test) {
    for (uint32_t place = 0; place < MADE_KINDS; place++) {
        for (uint32_t fault = 0; fault < MADE_FAULTS; fault++) {
            CHECK(test, keystore_kit_start());
            kit_made.fault_at = (made_kind)place;
            kit_made.fault = (made_fault)fault;
            scrub();
            for (uint32_t round = 0; round < 40; round++) {
                keystore_kit_turn();
                simclock_advance(&kit_clock, 500);
            }
            for (uint32_t round = 0; round < LOOK_ROUNDS && kit_keystore.job.stage != KEYSTORE_IDLE; round++) {
                simclock_advance(&kit_clock, 500);
                keystore_kit_turn();
            }
            CHECK_EQ_I64(test, kit_keystore.job.stage, KEYSTORE_IDLE);
            check_nothing(test);
        }
    }
}

static bool piece_is_zero(void) {
    for (size_t index = 0; index < sizeof kit_keystore.wire.piece; index++) {
        if (kit_keystore.wire.piece[index] != 0) return false;
    }
    return true;
}

static void t_the_sign_in_is_gone_as_soon_as_it_is_sent(ctest_t *test) {
    CHECK(test, keystore_kit_start());
    kit_made.fault_at = MADE_LOGIN;
    kit_made.fault = MADE_SILENT;
    while (kit_made.asked[MADE_LOGIN] == 0) keystore_kit_turn();
    CHECK_EQ_I64(test, kit_keystore.job.stage, KEYSTORE_ASK_TOKEN);
    CHECK(test, !left_in_driver());
}

static void t_a_look_that_is_broken_off_leaves_nothing(ctest_t *test) {
    CHECK(test, keystore_kit_start());
    kit_made.piece = 1;
    kit_made.naps = 1;
    while (kit_made.asked[MADE_VALUE] == 0 || kit_made.answer_sent + 20u < kit_made.answer_len) keystore_kit_turn();
    CHECK(test, left_in_driver());
    CHECK(test, piece_is_zero());
    kit_made.down = true;
    CHECK_EQ_I64(test, kit_fetch("MADE_UP_BOT", "one.example"), KEYSTORE_UNREACHABLE);
    CHECK(test, !left_in_driver());
    CHECK_EQ_U64(test, kit_made.open, 0);
}

static void t_a_wiped_driver_is_zero_and_closed(ctest_t *test) {
    CHECK(test, keystore_kit_start());
    kit_made.fault_at = MADE_LOGIN;
    kit_made.fault = MADE_SILENT;
    keystore_kit_turn();
    keystore_kit_turn();
    CHECK_EQ_U64(test, kit_made.open, 1);
    keystore_wipe(&kit_keystore);
    CHECK_EQ_U64(test, kit_made.open, 0);
    CHECK(test, !left_in_driver());
    CHECK_EQ_I64(test, kit_fetch("MADE_UP_BOT", "one.example"), KEYSTORE_ABSENT);
}

CTEST_SUITE("keystore_nothing",
            {"the_search_finds_what_is_there", t_the_search_finds_what_is_there},
            {"nothing_is_left", t_nothing_is_left},
            {"nothing_is_left_when_locked_absent_or_refused", t_nothing_is_left_when_locked_absent_or_refused},
            {"nothing_is_left_after_a_look", t_nothing_is_left_after_a_look},
            {"the_sign_in_is_gone_as_soon_as_it_is_sent", t_the_sign_in_is_gone_as_soon_as_it_is_sent},
            {"a_look_that_is_broken_off_leaves_nothing", t_a_look_that_is_broken_off_leaves_nothing},
            {"a_wiped_driver_is_zero_and_closed", t_a_wiped_driver_is_zero_and_closed})
