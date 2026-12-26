#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/base/core/buf.h"
#include "lib/ds/wholeask/tests/wholeask_kit.h"
#include "lib/ds/wholeask/wholeask.h"

enum { TEXT_BYTES = 65536, NAME_BYTES = 4 };

static char g_text[TEXT_BYTES];
static char g_names[BUILDASK_PARTS][BUILDASK_REDS][NAME_BYTES];
static buildask_answer g_back;

static void expect(ctest_t *test, wholeask_kit *kit, buildask_verdict verdict) {
    CHECK_EQ_I64(test, wholeask_kit_join(kit).verdict, verdict);
    CHECK_EQ_STR(test, buildask_reason_text(kit->joined.judged.reason), "");
    CHECK(test, kit->agreed);
}

static void check_name(ctest_t *test, core_str_t name, const char *wanted) {
    CHECK(test, core_str_eq(name, core_str_from_cstr(wanted)));
}

static void touch(buildask_answer *answer, const char *names) {
    answer->touched = strlen(names);
    for (uint64_t row = 0; row < answer->touched; row++) answer->touched_names[row] = (core_str_t){names + row, 1};
}

static void costs(buildask_answer *answer, uint64_t waited_ms, uint64_t ended_ms, uint64_t peak_bytes) {
    answer->waited_ms = waited_ms;
    answer->ended_ms = ended_ms;
    answer->peak_bytes = peak_bytes;
}

static void reds(buildask_answer *answer, uint64_t machine, uint64_t count, uint64_t first_ms) {
    answer->machine = machine;
    wholeask_kit_red(answer, count, "r");
    answer->first_red_ms = first_ms;
}

static wholeask_kit *sums(ctest_t *test) {
    wholeask_kit *kit = wholeask_kit_three();
    CHECK(test, kit != NULL);
    if (kit == NULL) return NULL;
    kit->parts[0].machine = 3;
    kit->parts[0].ran = 4;
    kit->parts[0].stored = 2;
    kit->parts[0].level = BUILDASK_CLEAN_MACHINE;
    costs(&kit->parts[0], 40, 5000, 700);
    touch(&kit->parts[0], "ab");
    kit->parts[1].ran = 5;
    kit->parts[1].stored = 1;
    costs(&kit->parts[1], 90, 9000, 300);
    touch(&kit->parts[1], "cde");
    reds(&kit->parts[1], 7, 1, 600);
    kit->parts[2].ran = 0;
    kit->parts[2].stored = 5;
    kit->parts[2].covered = 5;
    kit->parts[2].level = BUILDASK_CLEAN_MACHINE;
    costs(&kit->parts[2], 10, 7000, 900);
    reds(&kit->parts[2], 9, 2, 800);
    return kit;
}

static void check_sums(ctest_t *test, const buildask_answer *into) {
    CHECK_EQ_U64(test, into->required, 18);
    CHECK_EQ_U64(test, into->covered, 17);
    CHECK_EQ_U64(test, into->ran, 9);
    CHECK_EQ_U64(test, into->stored, 8);
    CHECK_EQ_U64(test, into->red, 3);
    CHECK_EQ_U64(test, into->waited_ms, 90);
    CHECK_EQ_U64(test, into->first_red_ms, 600);
    CHECK_EQ_U64(test, into->ended_ms, 9000);
    CHECK_EQ_U64(test, into->peak_bytes, 900);
    CHECK_EQ_U64(test, into->touched, 3);
    CHECK_EQ_U64(test, into->level, BUILDASK_SHARED_MACHINE);
    CHECK_EQ_U64(test, into->machine, 0);
    CHECK_EQ_U64(test, into->reds[0].machine, 7);
    CHECK_EQ_U64(test, into->reds[1].machine, 9);
    CHECK_EQ_U64(test, into->reds[2].machine, 9);
    check_name(test, into->touched_names[0], "c");
    check_name(test, into->touched_names[2], "e");
}

static void t_the_sums_are_these(ctest_t *test) {
    static const buildask_digest none = {{0}};
    wholeask_kit *kit = sums(test);
    if (kit == NULL) return;
    expect(test, kit, BUILDASK_RED);
    check_sums(test, &kit->into);
    CHECK(test, memcmp(&kit->into.log, &none, sizeof none) == 0);
    CHECK_EQ_U64(test, kit->into.not_covered.len, 0);
    CHECK_EQ_U64(test, kit->into.check_count, 1);
    kit->parts[0].not_covered = core_str_from_cstr("the search for new inputs");
    expect(test, kit, BUILDASK_RED);
    check_name(test, kit->into.not_covered, "the search for new inputs");
}

static void t_the_machine_stays_when_all_parts_had_one(ctest_t *test) {
    wholeask_kit *kit = wholeask_kit_three();
    CHECK(test, kit != NULL);
    if (kit == NULL) return;
    expect(test, kit, BUILDASK_GREEN);
    CHECK_EQ_U64(test, kit->into.machine, 5);
    kit->parts[1].machine = 6;
    expect(test, kit, BUILDASK_GREEN);
    CHECK_EQ_U64(test, kit->into.machine, 0);
    wholeask_kit_answer(kit, 1);
    kit->parts[0].machine = 0;
    expect(test, kit, BUILDASK_GREEN);
    CHECK_EQ_U64(test, kit->into.machine, 0);
}

static void t_a_machine_fault_gives_its_costs_and_nothing_else(ctest_t *test) {
    wholeask_kit *kit = wholeask_kit_three();
    CHECK(test, kit != NULL);
    if (kit == NULL) return;
    kit->parts[1].verdict = BUILDASK_MACHINE_FAULT;
    kit->parts[1].level = BUILDASK_REHEARSAL;
    costs(&kit->parts[1], 70, 80000, 5000);
    touch(&kit->parts[1], "xyz");
    expect(test, kit, BUILDASK_MACHINE_FAULT);
    CHECK_EQ_U64(test, kit->into.waited_ms, 70);
    CHECK_EQ_U64(test, kit->into.ended_ms, 80000);
    CHECK_EQ_U64(test, kit->into.peak_bytes, 5000);
    CHECK_EQ_U64(test, kit->into.level, BUILDASK_REHEARSAL);
    CHECK_EQ_U64(test, kit->into.touched, 1);
    CHECK_EQ_U64(test, kit->into.ran, 12);
}

static void name_reds(buildask_answer *answer, uint32_t part, uint64_t count) {
    answer->verdict = BUILDASK_RED;
    answer->red = count;
    for (uint32_t row = 0; row < count && row < BUILDASK_REDS; row++) {
        char *name = g_names[part][row];
        name[0] = (char)('a' + part);
        name[1] = (char)('a' + row);
        answer->reds[row] = (buildask_red){{name, 2}, {"", 0}, answer->machine};
    }
}

static void t_the_first_sixteen_reds_are_named(ctest_t *test) {
    wholeask_kit *kit = wholeask_kit_three();
    CHECK(test, kit != NULL);
    if (kit == NULL) return;
    name_reds(&kit->parts[0], 0, 10);
    name_reds(&kit->parts[1], 1, BUILDASK_REDS + 1u);
    name_reds(&kit->parts[2], 2, 3);
    expect(test, kit, BUILDASK_RED);
    CHECK_EQ_U64(test, kit->into.red, 30);
    check_name(test, kit->into.reds[9].name, "aj");
    check_name(test, kit->into.reds[10].name, "ba");
    check_name(test, kit->into.reds[15].name, "bf");
}

static void t_a_red_check_outside_part_one_stays_red(ctest_t *test) {
    wholeask_kit *kit = wholeask_kit_three();
    CHECK(test, kit != NULL);
    if (kit == NULL) return;
    kit->parts[1].check_count = 2;
    kit->parts[1].checks[0] = wholeask_kit_check("other", BUILDASK_CHECK_GREEN);
    kit->parts[1].checks[1] = wholeask_kit_check("second", BUILDASK_CHECK_GREEN);
    expect(test, kit, BUILDASK_GREEN);
    CHECK_EQ_U64(test, kit->into.check_count, 1);
    check_name(test, kit->into.checks[0].name, "structure");
    kit->parts[1].checks[1].said = BUILDASK_CHECK_RED;
    expect(test, kit, BUILDASK_RED);
    CHECK_EQ_U64(test, kit->into.check_count, 2);
    check_name(test, kit->into.checks[1].name, "second");
}

static void t_the_sums_end_at_the_largest_number(ctest_t *test) {
    wholeask_kit *kit = wholeask_kit_three();
    CHECK(test, kit != NULL);
    if (kit == NULL) return;
    kit->parts[0].ran = UINT64_MAX;
    kit->parts[1].stored = UINT64_MAX;
    kit->parts[2].ran = 3;
    kit->parts[2].stored = 3;
    expect(test, kit, BUILDASK_GREEN);
    CHECK_EQ_U64(test, kit->into.ran, UINT64_MAX);
    CHECK_EQ_U64(test, kit->into.stored, UINT64_MAX);
}

static void t_a_joined_answer_can_be_stored(ctest_t *test) {
    core_buf_t into;
    wholeask_kit *kit = sums(test);
    if (kit == NULL) return;
    expect(test, kit, BUILDASK_RED);
    CHECK(test, core_buf_init(&into, g_text, sizeof g_text) && buildask_answer_write(&into, &kit->into));
    CHECK(test, buildask_answer_read(core_buf_str(&into), &g_back));
    check_sums(test, &g_back);
}

CTEST_SUITE("wholeask_sum", {"the_sums_are_these", t_the_sums_are_these},
            {"the_machine_stays_when_all_parts_had_one", t_the_machine_stays_when_all_parts_had_one},
            {"a_machine_fault_gives_its_costs_and_nothing_else", t_a_machine_fault_gives_its_costs_and_nothing_else},
            {"the_first_sixteen_reds_are_named", t_the_first_sixteen_reds_are_named},
            {"a_red_check_outside_part_one_stays_red", t_a_red_check_outside_part_one_stays_red},
            {"the_sums_end_at_the_largest_number", t_the_sums_end_at_the_largest_number},
            {"a_joined_answer_can_be_stored", t_a_joined_answer_can_be_stored})
