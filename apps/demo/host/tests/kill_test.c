#include <string.h>

#include "apps/demo/file/demo_b_so_bytes.h"
#include "apps/demo/host/tests/harm_kit.h"
#include "apps/demo/host/tests/life.h"
#include "ctest/ctest.h"

extern int usleep(unsigned int micros);

enum { SHARES = 24, STEPS_LEAST = 40, RANDOM_KILLS = 4, RANDOM_CALLS = 1500, READING_CALLS = 60, RANDOM_US = 400000 };

static life_answer answer;

static void check_steps(ctest_t *test, uint32_t first) {
    const steps_order order = {.after_exchange = HARM_AFTER_EXCHANGE, .files_before = HARM_FILES_BEFORE, .from_its_opening = true};
    CHECK_EQ_STR(test, harm_over((harm_share){.order = order, .first = first, .shares = SHARES, .least = STEPS_LEAST}), "right");
}

static void t_a_kill_at_a_random_call(ctest_t *test) {
    CHECK(test, harm_lay_more());
    for (uint32_t seed = 1; seed <= RANDOM_KILLS; seed++) {
        steps_seen steps = {.calls = 0};
        steps_order order = {.harm_at = harm_drawn(seed, RANDOM_CALLS), .after_exchange = HARM_AFTER_EXCHANGE, .every_call = true};
        CHECK_EQ_STR(test, harm_at(order, &steps), "right");
    }
}

static void t_a_kill_while_the_file_is_read(ctest_t *test) {
    CHECK(test, harm_lay_more());
    for (uint32_t seed = 1; seed <= RANDOM_KILLS; seed++) {
        steps_seen steps = {.calls = 0};
        steps_order order = {.harm_at = harm_drawn(seed, READING_CALLS), .after_exchange = HARM_AFTER_EXCHANGE,
                             .files_before = HARM_FILES_BEFORE, .every_call = true};
        CHECK_EQ_STR(test, harm_at(order, &steps), "right");
    }
}

static void t_a_kill_at_a_random_moment(ctest_t *test) {
    CHECK(test, harm_lay_more());
    for (uint32_t seed = 1; seed <= RANDOM_KILLS; seed++) {
        CHECK(test, life_restore() && life_start() && harm_client_begins());
        (void)usleep(harm_drawn(seed + RANDOM_KILLS, RANDOM_US));
        life_kill();
        CHECK(test, harm_client_ends());
        CHECK_EQ_STR(test, harm_holds(true) ? "right" : harm_problem(), "right");
    }
}

static bool the_first_one_answers(void) {
    return life_serves() && life_ask(life_hello, &answer) && strstr(answer.text, "\"0.1.0\"") != NULL;
}

static void t_two_kills_and_the_first_one_stays(ctest_t *test) {
    CHECK(test, harm_lay((order_kit_file){.bytes = demo_b_so_bytes, .size = demo_b_so_bytes_len, .number = 2}));
    CHECK(test, life_start() && life_said("exchanged; requests waited"));
    life_kill();
    CHECK(test, life_start() && life_said("exchanged; requests waited"));
    life_kill();
    CHECK(test, life_start() && life_said("the program ended twice with this application") && the_first_one_answers());
    CHECK_EQ_I64(test, life_stop(), 0);
}

static void t_steps_00(ctest_t *test) { check_steps(test, 0); }
static void t_steps_01(ctest_t *test) { check_steps(test, 1); }
static void t_steps_02(ctest_t *test) { check_steps(test, 2); }
static void t_steps_03(ctest_t *test) { check_steps(test, 3); }
static void t_steps_04(ctest_t *test) { check_steps(test, 4); }
static void t_steps_05(ctest_t *test) { check_steps(test, 5); }
static void t_steps_06(ctest_t *test) { check_steps(test, 6); }
static void t_steps_07(ctest_t *test) { check_steps(test, 7); }
static void t_steps_08(ctest_t *test) { check_steps(test, 8); }
static void t_steps_09(ctest_t *test) { check_steps(test, 9); }
static void t_steps_10(ctest_t *test) { check_steps(test, 10); }
static void t_steps_11(ctest_t *test) { check_steps(test, 11); }
static void t_steps_12(ctest_t *test) { check_steps(test, 12); }
static void t_steps_13(ctest_t *test) { check_steps(test, 13); }
static void t_steps_14(ctest_t *test) { check_steps(test, 14); }
static void t_steps_15(ctest_t *test) { check_steps(test, 15); }
static void t_steps_16(ctest_t *test) { check_steps(test, 16); }
static void t_steps_17(ctest_t *test) { check_steps(test, 17); }
static void t_steps_18(ctest_t *test) { check_steps(test, 18); }
static void t_steps_19(ctest_t *test) { check_steps(test, 19); }
static void t_steps_20(ctest_t *test) { check_steps(test, 20); }
static void t_steps_21(ctest_t *test) { check_steps(test, 21); }
static void t_steps_22(ctest_t *test) { check_steps(test, 22); }
static void t_steps_23(ctest_t *test) { check_steps(test, 23); }

CTEST_SUITE("kill",
            {"a_kill_at_a_random_call", t_a_kill_at_a_random_call},
            {"a_kill_while_the_file_is_read", t_a_kill_while_the_file_is_read},
            {"a_kill_at_a_random_moment", t_a_kill_at_a_random_moment},
            {"two_kills_and_the_first_one_stays", t_two_kills_and_the_first_one_stays},
            {"steps_00", t_steps_00}, {"steps_01", t_steps_01}, {"steps_02", t_steps_02},
            {"steps_03", t_steps_03}, {"steps_04", t_steps_04}, {"steps_05", t_steps_05},
            {"steps_06", t_steps_06}, {"steps_07", t_steps_07}, {"steps_08", t_steps_08},
            {"steps_09", t_steps_09}, {"steps_10", t_steps_10}, {"steps_11", t_steps_11},
            {"steps_12", t_steps_12}, {"steps_13", t_steps_13}, {"steps_14", t_steps_14},
            {"steps_15", t_steps_15}, {"steps_16", t_steps_16}, {"steps_17", t_steps_17},
            {"steps_18", t_steps_18}, {"steps_19", t_steps_19}, {"steps_20", t_steps_20},
            {"steps_21", t_steps_21}, {"steps_22", t_steps_22}, {"steps_23", t_steps_23})
