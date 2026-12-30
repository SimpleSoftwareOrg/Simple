#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/ds/relline/relline.h"
#include "lib/ds/relline/tests/relline_kit.h"

enum { SYSTEMS = RELLINE_SYSTEMS + 1, LAST = RELLINE_KIT_ROWS - 1 };

typedef struct place {
    uint32_t from;
    uint32_t version;
    uint32_t repair;
} place;

static relline g_line;
static relline g_before;
static relline_landed g_rows[RELLINE_KIT_ROWS];
static relline_system g_systems[SYSTEMS];

static void refused(ctest_t *test, const relline_order *order, relline_rc wanted) {
    relline_answer answer;
    memcpy(&g_before, &g_line, sizeof g_before);
    answer = relline_cut(&g_line, order);
    CHECK_EQ_U64(test, answer.rc, wanted);
    CHECK_EQ_U64(test, answer.number, 0);
    CHECK(test, !answer.complete);
    CHECK_EQ_MEM(test, &g_line, sizeof g_line, &g_before, sizeof g_before);
}

static void place_refused(ctest_t *test, place asked, relline_rc wanted) {
    relline_order order = relline_kit_order(g_rows, asked.from, asked.version, asked.repair);
    refused(test, &order, wanted);
}

static void place_taken(ctest_t *test, place asked) {
    relline_order order = relline_kit_order(g_rows, asked.from, asked.version, asked.repair);
    CHECK_EQ_U64(test, relline_cut(&g_line, &order).rc, RELLINE_DONE);
}

static void begin_two(ctest_t *test) {
    relline_kit_rows(g_rows);
    (void)relline_begin(&g_line, 0);
    place_taken(test, (place){0, 4, 0});
    place_taken(test, (place){1, 8, 0});
}

static void t_a_digest_is_never_empty(ctest_t *test) {
    relline_order order;
    begin_two(test);
    order = relline_kit_order(g_rows, 2, 12, 0);
    order.program = (relline_digest){.bytes = {0}};
    refused(test, &order, RELLINE_NO_DIGEST);
    order.program.bytes[RELLINE_DIGEST_BYTES - 1] = 1;
    for (uint32_t index = 0; index < SYSTEMS; index++) g_systems[index] = (relline_system){.digest = order.program, .system = index};
    order.systems = g_systems;
    order.system_count = SYSTEMS;
    refused(test, &order, RELLINE_SYSTEMS_FULL);
    order.system_count = 2;
    g_systems[1].digest = (relline_digest){.bytes = {0}};
    refused(test, &order, RELLINE_NO_DIGEST);
    g_systems[1].digest = order.program;
    CHECK_EQ_U64(test, relline_cut(&g_line, &order).rc, RELLINE_DONE);
}

static void row_refused(ctest_t *test, relline_landed row) {
    relline_kit_rows(g_rows);
    g_rows[LAST] = row;
    place_refused(test, (place){2, 9, 0}, RELLINE_BAD_ROW);
}

static void t_a_bad_row_is_refused(ctest_t *test) {
    begin_two(test);
    row_refused(test, (relline_landed){.change = {.approval = 1, .number = 0, .version = 9}, .apps = 1});
    row_refused(test, (relline_landed){.change = {.approval = 1, .number = 0, .version = 9}, .apps = 2});
    row_refused(test, (relline_landed){.change = {.approval = 1, .number = 9, .version = 0}, .apps = 1});
    row_refused(test, (relline_landed){.change = {.approval = 1, .number = 9, .version = 9}, .apps = RELLINE_ALL_APPS + 1});
}

static void t_the_first_cut_needs_a_place(ctest_t *test) {
    relline_kit_rows(g_rows);
    (void)relline_begin(&g_line, 0);
    place_refused(test, (place){0, 0, 0}, RELLINE_OLDER_PLACE);
    place_refused(test, (place){1, 4, 0}, RELLINE_NO_SUCH_RELEASE);
    place_refused(test, (place){0, 0, 102}, RELLINE_NO_SUCH_RELEASE);
}

static void t_a_cut_needs_its_release_and_a_place(ctest_t *test) {
    begin_two(test);
    place_refused(test, (place){3, 9, 0}, RELLINE_NO_SUCH_RELEASE);
    place_refused(test, (place){0, 9, 0}, RELLINE_NO_SUCH_RELEASE);
    place_refused(test, (place){2, 7, 0}, RELLINE_OLDER_PLACE);
    place_taken(test, (place){2, 8, 0});
    CHECK_EQ_U64(test, relline_find(&g_line, 3)->change_count, 0);
}

static void t_a_repair_must_be_new_here(ctest_t *test) {
    begin_two(test);
    place_refused(test, (place){2, 0, 105}, RELLINE_NO_REPAIR);
    place_refused(test, (place){2, 0, 103}, RELLINE_NO_REPAIR);
    place_refused(test, (place){2, 0, 999}, RELLINE_NO_REPAIR);
    place_taken(test, (place){1, 0, 105});
    place_refused(test, (place){3, 0, 105}, RELLINE_NO_REPAIR);
}

CTEST_SUITE("relline_refusal",
            {"a_digest_is_never_empty", t_a_digest_is_never_empty},
            {"a_bad_row_is_refused", t_a_bad_row_is_refused},
            {"the_first_cut_needs_a_place", t_the_first_cut_needs_a_place},
            {"a_cut_needs_its_release_and_a_place", t_a_cut_needs_its_release_and_a_place},
            {"a_repair_must_be_new_here", t_a_repair_must_be_new_here})
