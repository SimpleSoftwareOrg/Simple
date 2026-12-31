#include <string.h>

#include "apps/demo/file/demo_b_so_bytes.h"
#include "apps/demo/host/tests/harm_kit.h"
#include "apps/demo/host/tests/life.h"
#include "ctest/ctest.h"

enum { RANDOM_KILLS = 4, RANDOM_CALLS = 1500, READING_CALLS = 60, RANDOM_ANSWERS = 40 };

static life_answer answer;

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

static void check_a_kill(ctest_t *test, bool is_exchanged, uint32_t answers) {
    CHECK(test, harm_lay_more() && life_restore() && life_start() && harm_client_begins());
    if (is_exchanged) CHECK(test, life_said("exchanged; requests waited"));
    CHECK(test, harm_client_answers(answers));
    life_kill();
    CHECK(test, harm_client_ends());
    CHECK_EQ_STR(test, harm_holds(true) ? "right" : harm_problem(), "right");
}

static void t_a_kill_before_an_answer(ctest_t *test) {
    check_a_kill(test, false, 0);
}

static void t_a_kill_after_a_random_answer(ctest_t *test) {
    check_a_kill(test, false, harm_drawn(2, RANDOM_ANSWERS));
}

static void t_a_kill_right_after_the_exchange(ctest_t *test) {
    check_a_kill(test, true, 0);
}

static void t_a_kill_some_answers_after_the_exchange(ctest_t *test) {
    check_a_kill(test, true, harm_drawn(3, RANDOM_ANSWERS));
}

static bool the_first_one_answers(void) {
    return life_serves() && life_ask(life_hello, &answer) && strstr(answer.text, "\"0.1.0\"") != NULL;
}

static bool the_second_one_answers(void) {
    return life_serves() && life_ask(life_hello, &answer) && strstr(answer.text, "\"0.2.0\"") != NULL;
}

static void t_two_kills_and_the_first_one_stays(ctest_t *test) {
    CHECK(test, harm_lay((order_kit_file){.bytes = demo_b_so_bytes, .size = demo_b_so_bytes_len, .number = 2}));
    CHECK(test, life_start() && life_said("exchanged; requests waited"));
    life_kill();
    CHECK(test, life_start() && the_second_one_answers());
    life_kill();
    CHECK(test, life_start() && life_said("the program ended twice with this application") && the_first_one_answers());
    CHECK_EQ_I64(test, life_stop(), 0);
}

static const ctest_case_t cases[] = {
            {"a_kill_at_a_random_call", t_a_kill_at_a_random_call},
            {"a_kill_while_the_file_is_read", t_a_kill_while_the_file_is_read},
            {"a_kill_before_an_answer", t_a_kill_before_an_answer},
            {"a_kill_after_a_random_answer", t_a_kill_after_a_random_answer},
            {"a_kill_right_after_the_exchange", t_a_kill_right_after_the_exchange},
            {"a_kill_some_answers_after_the_exchange", t_a_kill_some_answers_after_the_exchange},
            {"two_kills_and_the_first_one_stays", t_two_kills_and_the_first_one_stays},
};

int main(int count, char **words) {
    return ctest_run(count, words, "kill", cases, sizeof cases / sizeof cases[0]);
}
