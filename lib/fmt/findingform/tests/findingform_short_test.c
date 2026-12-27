#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/findingform/tests/findingformkit.h"

static findingform form;
static char output[FINDINGFORMKIT_SHORT_ROOM];
static char filler[FINDINGFORM_WHY_MAX + 1];
static char max_path[FINDINGFORM_PATH_MAX + 1];
static core_buf_t into;

static void start_repair(uint32_t count) {
    findingformkit_sample(&form);
    form.whole = true;
    form.verdict = FINDINGFORM_REPAIR;
    form.count = count;
}

static void check_short(ctest_t *test, const char *expected) {
    CHECK(test, core_buf_init(&into, output, sizeof output));
    CHECK(test, findingform_short(&form, &into));
    CHECK_EQ_STR(test, core_buf_cstr(&into), expected);
    CHECK(test, core_buf_len(&into) <= FINDINGFORM_SHORT_BYTES);
}

static void t_three_musts_and_note_shapes(ctest_t *test) {
    start_repair(4u);
    form.finding[1] = (findingform_finding){
        .path = core_str_from_cstr("lib/door/entry.c"),
        .why = core_str_from_cstr("File has no check."),
        .place = 0u,
        .weight = FINDINGFORM_MUST,
    };
    form.finding[2] = (findingform_finding){
        .path = core_str_from_cstr("-"),
        .why = core_str_from_cstr("No owner is named."),
        .place = 0u,
        .weight = FINDINGFORM_MUST,
    };
    form.finding[3] = (findingform_finding){
        .path = core_str_from_cstr("lib/door/README.md"),
        .why = core_str_from_cstr("The limit is missing."),
        .place = 0u,
        .weight = FINDINGFORM_NOTE,
    };
    check_short(test,
                "A reader found 3 things that must be repaired in this change:\n"
                "1. lib/door/entry.c line 12: A ticket that was used gets in a second time after a restart.\n"
                "2. lib/door/entry.c: File has no check.\n"
                "3. Not in a file: No owner is named.\n"
                "The whole reading has 1 note more.\n");
}

static void t_one_must_and_note_plurals(ctest_t *test) {
    start_repair(1u);
    check_short(test,
                "A reader found 1 thing that must be repaired in this change:\n"
                "1. lib/door/entry.c line 12: A ticket that was used gets in a second time after a restart.\n");
    start_repair(3u);
    form.finding[1].weight = FINDINGFORM_NOTE;
    form.finding[2] = form.finding[1];
    check_short(test,
                "A reader found 1 thing that must be repaired in this change:\n"
                "1. lib/door/entry.c line 12: A ticket that was used gets in a second time after a restart.\n"
                "The whole reading has 2 notes more.\n");
}

static void check_has(ctest_t *test, const char *needle, size_t exact) {
    CHECK(test, core_buf_init(&into, output, sizeof output));
    CHECK(test, findingform_short(&form, &into));
    CHECK(test, core_buf_len(&into) <= FINDINGFORM_SHORT_BYTES);
    if (exact > 0u) CHECK_EQ_U64(test, core_buf_len(&into), exact);
    CHECK(test, core_str_find(core_buf_str(&into), core_str_from_cstr(needle)) != CORE_NPOS);
}

static void t_tail_wording_when_musts_are_omitted(ctest_t *test) {
    memset(filler, 'a', FINDINGFORM_WHY_MAX);
    start_repair(3u);
    for (uint32_t place = 0u; place < 3u; place++) {
        form.finding[place] = (findingform_finding){
            .path = core_str_from_cstr("a.c"),
            .why = {filler, FINDINGFORM_WHY_MAX},
            .place = 1u,
            .weight = FINDINGFORM_MUST,
        };
    }
    check_has(test, "\n2 more are in the whole reading.\n", 0u);
    form.count = 4u;
    form.finding[3] = (findingform_finding){core_str_from_cstr("b.c"), core_str_from_cstr("note text"), 0u, FINDINGFORM_NOTE, 0u, 0u};
    check_has(test, "\n2 more are in the whole reading, and 1 note.\n", 0u);
    CHECK(test, core_str_find(core_buf_str(&into), core_str_from_cstr("note text")) == CORE_NPOS);
    form.count = 5u;
    form.finding[4] = form.finding[3];
    check_has(test, "\n2 more are in the whole reading, and 2 notes.\n", 0u);
}

static void t_first_that_does_not_fit_ends_list(ctest_t *test) {
    memset(filler, 'a', FINDINGFORM_WHY_MAX);
    start_repair(3u);
    form.finding[0] = (findingform_finding){core_str_from_cstr("a.c"), {filler, FINDINGFORM_WHY_MAX}, 1u, FINDINGFORM_MUST, 0u, 0u};
    form.finding[1] = form.finding[0];
    form.finding[2] = (findingform_finding){core_str_from_cstr("b.c"), core_str_from_cstr("short tail item"), 2u, FINDINGFORM_MUST, 0u, 0u};
    CHECK(test, core_buf_init(&into, output, sizeof output));
    CHECK(test, findingform_short(&form, &into));
    CHECK(test, core_str_find(core_buf_str(&into), core_str_from_cstr("short tail item")) == CORE_NPOS);
    CHECK(test, core_str_find(core_buf_str(&into), core_str_from_cstr("\n2 more are in the whole reading.\n")) != CORE_NPOS);
}

static void t_sixty_four_longest_findings(ctest_t *test) {
    memset(max_path, 'p', FINDINGFORM_PATH_MAX);
    memset(filler, 'w', FINDINGFORM_WHY_MAX);
    start_repair(FINDINGFORM_MAX);
    for (uint32_t place = 0u; place < FINDINGFORM_MAX; place++) {
        form.finding[place] = (findingform_finding){
            .path = {max_path, FINDINGFORM_PATH_MAX},
            .why = {filler, FINDINGFORM_WHY_MAX},
            .place = UINT32_MAX,
            .weight = FINDINGFORM_MUST,
        };
    }
    CHECK(test, core_buf_init(&into, output, sizeof output));
    CHECK(test, findingform_short(&form, &into));
    CHECK(test, core_buf_len(&into) <= FINDINGFORM_SHORT_BYTES);
    CHECK(test, core_str_find(core_buf_str(&into), core_str_from_cstr("\n63 more are in the whole reading.\n")) != CORE_NPOS);
}

static void t_exact_2048_and_tail_reservation(ctest_t *test) {
    static const size_t head_len = sizeof "A reader found 2 things that must be repaired in this change:\n" - 1u;
    static const size_t prefix_len = sizeof "1. a.c: " - 1u;
    size_t room_for_two = FINDINGFORM_SHORT_BYTES - head_len - 2u * (prefix_len + 1u);
    memset(filler, 'z', FINDINGFORM_WHY_MAX);
    start_repair(2u);
    form.finding[0] = (findingform_finding){core_str_from_cstr("a.c"), {filler, 1000u}, 0u, FINDINGFORM_MUST, 0u, 0u};
    form.finding[1] = (findingform_finding){core_str_from_cstr("a.c"), {filler, room_for_two - 1000u}, 0u, FINDINGFORM_MUST, 0u, 0u};
    CHECK(test, core_buf_init(&into, output, sizeof output));
    CHECK(test, findingform_short(&form, &into));
    CHECK_EQ_U64(test, core_buf_len(&into), FINDINGFORM_SHORT_BYTES);
    CHECK(test, core_str_find(core_buf_str(&into), core_str_from_cstr("more are in")) == CORE_NPOS);
    form.finding[1].why.len++;
    check_has(test, "\n1 more are in the whole reading.\n", 0u);
    form.count = 3u;
    form.finding[1].why.len -= 10u;
    form.finding[2] = (findingform_finding){core_str_from_cstr("a.c"), {filler, 900u}, 0u, FINDINGFORM_MUST, 0u, 0u};
    check_has(test, "\n2 more are in the whole reading.\n", 0u);
    form.finding[1].why.len = room_for_two - 1000u - (sizeof "1 more are in the whole reading.\n" - 1u);
    check_has(test, "\n1 more are in the whole reading.\n", FINDINGFORM_SHORT_BYTES);
}

static void check_notes_tail_edge(ctest_t *test, uint32_t notes, const char *exact_tail, const char *over_tail) {
    static const size_t head_len = sizeof "A reader found 2 things that must be repaired in this change:\n" - 1u;
    static const size_t first_len = sizeof "1. a.c: \n" - 1u + 1000u;
    static const size_t second_prefix_len = sizeof "2. a.c: \n" - 1u;
    size_t tail_len = strlen(exact_tail) - 1u;
    memset(filler, 'z', FINDINGFORM_WHY_MAX);
    start_repair(2u + notes);
    form.finding[0] = (findingform_finding){core_str_from_cstr("a.c"), {filler, 1000u}, 0u, FINDINGFORM_MUST, 0u, 0u};
    form.finding[1] = (findingform_finding){
        core_str_from_cstr("a.c"), {filler, FINDINGFORM_SHORT_BYTES - head_len - first_len - second_prefix_len - tail_len}, 0u, FINDINGFORM_MUST, 0u, 0u};
    for (uint32_t place = 0u; place < notes; place++) {
        form.finding[2u + place] = (findingform_finding){core_str_from_cstr("b.c"), core_str_from_cstr("note"), 0u, FINDINGFORM_NOTE, 0u, 0u};
    }
    check_has(test, exact_tail, FINDINGFORM_SHORT_BYTES);
    form.finding[1].why.len++;
    check_has(test, over_tail, 0u);
    CHECK(test, core_str_find(core_buf_str(&into), core_str_from_cstr("2. a.c:")) == CORE_NPOS);
}

static void t_tail_reservation_with_notes(ctest_t *test) {
    check_notes_tail_edge(test, 1u, "\nThe whole reading has 1 note more.\n", "\n1 more are in the whole reading, and 1 note.\n");
    check_notes_tail_edge(test, 10u, "\nThe whole reading has 10 notes more.\n", "\n1 more are in the whole reading, and 10 notes.\n");
}

static void check_second_edge(ctest_t *test, const char *path, uint32_t place, const char *shown_head) {
    static const size_t head_len = sizeof "A reader found 2 things that must be repaired in this change:\n" - 1u;
    static const size_t first_len = sizeof "1. a.c: \n" - 1u + 1000u;
    size_t prefix_len = strlen(shown_head) - 1u;
    memset(filler, 'z', FINDINGFORM_WHY_MAX);
    start_repair(2u);
    form.finding[0] = (findingform_finding){core_str_from_cstr("a.c"), {filler, 1000u}, 0u, FINDINGFORM_MUST, 0u, 0u};
    form.finding[1] = (findingform_finding){
        core_str_from_cstr(path), {filler, FINDINGFORM_SHORT_BYTES - head_len - first_len - prefix_len - 1u}, place, FINDINGFORM_MUST, 0u, 0u};
    check_has(test, shown_head, FINDINGFORM_SHORT_BYTES);
    CHECK(test, core_str_find(core_buf_str(&into), core_str_from_cstr("more are in")) == CORE_NPOS);
    form.finding[1].why.len++;
    check_has(test, "\n1 more are in the whole reading.\n", 0u);
    CHECK(test, core_str_find(core_buf_str(&into), core_str_from_cstr(shown_head)) == CORE_NPOS);
}

static void t_finding_shapes_at_2048(ctest_t *test) {
    check_second_edge(test, "a.c", 1u, "\n2. a.c line 1: ");
    check_second_edge(test, "-", 0u, "\n2. Not in a file: ");
    check_second_edge(test, "a.c", 10u, "\n2. a.c line 10: ");
}

static void t_refusals_and_small_buffer_keep_buffer(ctest_t *test) {
    start_repair(1u);
    form.verdict = FINDINGFORM_APPROVE;
    form.count = 0u;
    CHECK(test, core_buf_init(&into, output, sizeof output));
    core_buf_put_str(&into, core_str_from_cstr("before"));
    CHECK(test, !findingform_short(&form, &into));
    CHECK_EQ_STR(test, core_buf_cstr(&into), "before");
    form.verdict = FINDINGFORM_REPAIR;
    form.count = 1u;
    form.whole = false;
    CHECK(test, !findingform_short(&form, &into));
    CHECK_EQ_STR(test, core_buf_cstr(&into), "before");
    form.whole = true;
    CHECK(test, core_buf_init(&into, output, 20u));
    core_buf_put_str(&into, core_str_from_cstr("before"));
    CHECK(test, !findingform_short(&form, &into));
    CHECK_EQ_STR(test, core_buf_cstr(&into), "before");
    CHECK(test, !core_buf_overflow(&into));
}

static void t_partial_header_write_is_rolled_back(ctest_t *test) {
    start_repair(1u);
    CHECK(test, core_buf_init(&into, output, 100u));
    core_buf_put_str(&into, core_str_from_cstr("before"));
    CHECK(test, !findingform_short(&form, &into));
    CHECK_EQ_STR(test, core_buf_cstr(&into), "before");
    CHECK_EQ_U64(test, core_buf_len(&into), sizeof "before" - 1u);
    CHECK(test, !core_buf_overflow(&into));
}

static void t_count_above_max_refused(ctest_t *test) {
    start_repair(FINDINGFORM_MAX + 1u);
    CHECK(test, core_buf_init(&into, output, sizeof output));
    core_buf_put_str(&into, core_str_from_cstr("before"));
    CHECK(test, !findingform_short(&form, &into));
    CHECK_EQ_STR(test, core_buf_cstr(&into), "before");
    CHECK(test, !core_buf_overflow(&into));
}

CTEST_SUITE("findingform_short", {"three_musts_and_note_shapes", t_three_musts_and_note_shapes},
            {"one_must_and_note_plurals", t_one_must_and_note_plurals},
            {"tail_wording_when_musts_are_omitted", t_tail_wording_when_musts_are_omitted},
            {"first_that_does_not_fit_ends_list", t_first_that_does_not_fit_ends_list},
            {"sixty_four_longest_findings", t_sixty_four_longest_findings},
            {"exact_2048_and_tail_reservation", t_exact_2048_and_tail_reservation},
            {"tail_reservation_with_notes", t_tail_reservation_with_notes},
            {"finding_shapes_at_2048", t_finding_shapes_at_2048},
            {"refusals_and_small_buffer_keep_buffer", t_refusals_and_small_buffer_keep_buffer},
            {"partial_header_write_is_rolled_back", t_partial_header_write_is_rolled_back},
            {"count_above_max_refused", t_count_above_max_refused})
