#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/fmt/buildask/tests/buildaskkit.h"

static buildaskkit_text text;
static buildask_question question;
static buildask_order order;
static buildask_answer answer;
static buildask_answer seen;

static void answer_with_two_reds(uint64_t machine, uint64_t first, uint64_t second) {
    buildaskkit_question(&question);
    buildaskkit_answer(&answer, &question);
    answer.key = buildaskkit_digest(1);
    answer.verdict = BUILDASK_RED;
    answer.machine = machine;
    answer.red = 2;
    answer.reds[0] = (buildask_red){core_str_from_cstr("//lib/a:a_test"), core_str_from_cstr("want 3, got 4"), first};
    answer.reds[1] = (buildask_red){core_str_from_cstr("//lib/b:b_test"), core_str_from_cstr("no end"), second};
}

static bool goes_there_and_back(void) {
    core_str_t written = buildaskkit_write_answer(&text, &answer);
    return written.len > 0u && buildask_answer_read(written, &seen);
}

static void t_an_answer_names_its_machine(ctest_t *test) {
    static const uint64_t machines[] = {1, BUILDASK_MACHINES};
    for (size_t index = 0; index < sizeof machines / sizeof machines[0]; index++) {
        answer_with_two_reds(machines[index], machines[index], machines[index]);
        CHECK(test, goes_there_and_back());
        CHECK_EQ_U64(test, seen.machine, machines[index]);
        CHECK_EQ_U64(test, seen.reds[1].machine, machines[index]);
    }
    answer_with_two_reds(0, 0, 0);
    CHECK(test, goes_there_and_back());
}

static void t_a_red_in_a_joined_answer_names_its_machine(ctest_t *test) {
    answer_with_two_reds(0, 3, 7);
    CHECK(test, goes_there_and_back());
    CHECK_EQ_U64(test, seen.machine, 0);
    CHECK_EQ_U64(test, seen.reds[0].machine, 3);
    CHECK_EQ_U64(test, seen.reds[1].machine, 7);
    CHECK(test, core_str_eq(seen.reds[1].name, core_str_from_cstr("//lib/b:b_test")));
}

static void t_an_answer_of_one_machine_has_reds_of_no_other(ctest_t *test) {
    answer_with_two_reds(3, 3, 7);
    CHECK(test, !goes_there_and_back());
    answer_with_two_reds(3, 3, 0);
    CHECK(test, !goes_there_and_back());
    CHECK(test, core_buf_len(&text.into) == 0u);
}

static core_str_t with_number(const char *mark, const char *number) {
    static char bytes[BUILDASKKIT_BYTES];
    core_buf_t into;
    core_str_t head;
    core_str_t tail;
    if (!core_str_split_once(core_buf_str(&text.into), core_str_from_cstr(mark), &head, &tail) || !core_buf_init(&into, bytes, sizeof bytes)) {
        return (core_str_t){NULL, 0};
    }
    core_buf_put_str(&into, head);
    core_buf_put_str(&into, core_str_from_cstr(number));
    core_buf_put_str(&into, tail);
    return core_buf_str(&into);
}

static void t_reading_refuses_the_same_machines(ctest_t *test) {
    answer_with_two_reds(3, 3, 3);
    CHECK(test, goes_there_and_back());
    CHECK(test, buildask_answer_read(with_number("machine 3\n", "machine 0\n"), &seen));
    CHECK(test, !buildask_answer_read(with_number("machine 3\n", "machine 7\n"), &seen));
    CHECK(test, !buildask_answer_read(with_number("red 3 //lib/b", "red 7 //lib/b"), &seen));
    CHECK_EQ_U64(test, seen.red, 0);
}

static void t_a_machine_has_a_highest_number(ctest_t *test) {
    answer_with_two_reds(0, BUILDASK_MACHINES, BUILDASK_MACHINES + 1);
    CHECK(test, !goes_there_and_back());
    answer_with_two_reds(BUILDASK_MACHINES + 1, BUILDASK_MACHINES + 1, BUILDASK_MACHINES + 1);
    answer.red = 0;
    CHECK(test, !goes_there_and_back());
}

static void t_only_machines_1_to_31_can_be_avoided(ctest_t *test) {
    static const uint64_t refused[] = {1, 1u << 4 | 1u, UINT64_C(1) << 32, UINT64_MAX - 1u};
    buildaskkit_order(&order);
    order.avoid = UINT64_C(1) << BUILDASK_AVOIDABLE;
    CHECK(test, buildaskkit_write_order(&text, &order).len > 0u);
    CHECK(test, buildask_order_read(core_buf_str(&text.into), &order));
    CHECK(test, !buildask_order_read(with_number("avoid 2147483648\n", "avoid 1\n"), &order));
    for (size_t index = 0; index < sizeof refused / sizeof refused[0]; index++) {
        buildaskkit_order(&order);
        order.avoid = refused[index];
        CHECK(test, buildaskkit_write_order(&text, &order).len == 0u);
    }
}

CTEST_SUITE("buildask_machine", {"an_answer_names_its_machine", t_an_answer_names_its_machine},
            {"a_red_in_a_joined_answer_names_its_machine", t_a_red_in_a_joined_answer_names_its_machine},
            {"an_answer_of_one_machine_has_reds_of_no_other", t_an_answer_of_one_machine_has_reds_of_no_other},
            {"reading_refuses_the_same_machines", t_reading_refuses_the_same_machines},
            {"a_machine_has_a_highest_number", t_a_machine_has_a_highest_number},
            {"only_machines_1_to_31_can_be_avoided", t_only_machines_1_to_31_can_be_avoided})
