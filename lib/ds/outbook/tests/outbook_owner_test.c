#include <stdbool.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/ds/outbook/tests/outbook_kit.h"

enum { ROWS = 16, NOW = 100, MUCH_LATER = 1000000, NOBODY = 0, OWNER = 7, OTHER = 8 };

static const outbook_place in_memory = OUTBOOK_MEMORY;
static const outbook_place on_disk = OUTBOOK_DISK;
static outbook g_book;

static void begin(void) {
    outbook_kit_begin(&g_book, ROWS, 1000, 1000);
}

static void put(uint32_t number, outbook_place place, uint64_t workspace, uint64_t used_s) {
    (void)outbook_kit_put(&g_book, outbook_kit_output(number, place, workspace, used_s));
}

static void use(uint32_t number, uint64_t workspace, uint64_t now_s) {
    outbook_digest digest = outbook_kit_digest(number);
    (void)outbook_use(&g_book, &digest, workspace, now_s);
}

static const outbook_row *find(uint32_t number) {
    outbook_digest digest = outbook_kit_digest(number);
    return outbook_find(&g_book, &digest);
}

static void expect(ctest_t *test, uint64_t now_s, const char *orders) {
    CHECK_EQ_STR(test, outbook_kit_settle(&g_book, now_s), orders);
}

static void put_two_workspaces(void) {
    begin();
    for (uint32_t number = 1; number <= 5; number++) put(number, number % 2 == 1 ? on_disk : in_memory, OWNER, number);
    put(6, in_memory, OTHER, 6);
    put(7, in_memory, NOBODY, 7);
}

static void t_only_the_last_state_stays_when_an_agent_is_done(ctest_t *test) {
    outbook_digest keep[] = {outbook_kit_digest(4), outbook_kit_digest(5), outbook_kit_digest(99)};
    put_two_workspaces();
    CHECK_EQ_U64(test, outbook_done(&g_book, OWNER, keep, 3), 3);
    CHECK_EQ_U64(test, outbook_done(&g_book, OWNER, keep, 3), 0);
    expect(test, NOW, "D1d D2m D3d");
    for (uint32_t number = 1; number <= 7; number++) CHECK(test, (find(number) != NULL) == (number >= 4));
    CHECK_EQ_U64(test, g_book.held[OUTBOOK_MEMORY], 300);
    CHECK_EQ_U64(test, g_book.held[OUTBOOK_DISK], 100);
    CHECK_EQ_U64(test, outbook_done(&g_book, OWNER, keep, 3), 0);
}

static void t_what_was_kept_once_goes_when_a_later_list_leaves_it_out(ctest_t *test) {
    outbook_digest keep = outbook_kit_digest(1);
    begin();
    put(1, in_memory, OWNER, 1);
    CHECK_EQ_U64(test, outbook_done(&g_book, OWNER, &keep, 1), 0);
    CHECK_EQ_U64(test, outbook_done(&g_book, OWNER, NULL, 0), 1);
    expect(test, NOW, "D1m");
}

static void t_a_kept_output_goes_after_a_day(ctest_t *test) {
    outbook_digest keep = outbook_kit_digest(1);
    begin();
    put(1, in_memory, OWNER, 1);
    (void)outbook_done(&g_book, OWNER, &keep, 1);
    expect(test, OUTBOOK_FORGOTTEN_S, "");
    expect(test, OUTBOOK_FORGOTTEN_S + 1, "D1m");
}

static void t_nobody_is_never_done(ctest_t *test) {
    begin();
    put(1, in_memory, NOBODY, 1);
    CHECK_EQ_U64(test, outbook_done(&g_book, NOBODY, NULL, 0), 0);
    expect(test, NOW, "");
}

static void t_what_two_have_used_stays(ctest_t *test) {
    begin();
    for (uint32_t number = 1; number <= 4; number++) put(number, in_memory, OWNER, number);
    use(1, OTHER, 10);
    use(2, NOBODY, 11);
    use(3, OWNER, 12);
    CHECK_EQ_U64(test, outbook_done(&g_book, OWNER, NULL, 0), 2);
    expect(test, NOW, "D4m D3m");
    expect(test, MUCH_LATER, "");
    CHECK(test, find(1) != NULL && find(2) != NULL);
}

static void t_a_second_put_is_a_use(ctest_t *test) {
    begin();
    put(1, in_memory, OWNER, 1);
    CHECK_EQ_U64(test, outbook_kit_put(&g_book, outbook_kit_output(1, in_memory, OTHER, 2)), OUTBOOK_KNOWN);
    CHECK_EQ_U64(test, find(1)->workspace, NOBODY);
    CHECK_EQ_U64(test, find(1)->used_s, 2);
    CHECK_EQ_U64(test, outbook_done(&g_book, OWNER, NULL, 0), 0);
    use(1, OWNER, 3);
    CHECK_EQ_U64(test, find(1)->workspace, NOBODY);
}

static void t_a_forgotten_workspace_goes_after_a_day(ctest_t *test) {
    begin();
    put(1, in_memory, OWNER, 1000);
    put(2, in_memory, OWNER, 2000);
    put(3, in_memory, NOBODY, 5);
    expect(test, 87399, "");
    expect(test, 87400, "D1m");
    CHECK(test, find(2) != NULL && find(3) != NULL);
}

static void t_a_pinned_one_goes_when_it_is_let_go(ctest_t *test) {
    outbook_digest digest = outbook_kit_digest(1);
    begin();
    put(1, in_memory, OWNER, 1);
    CHECK(test, outbook_pin(&g_book, &digest));
    CHECK_EQ_U64(test, outbook_done(&g_book, OWNER, NULL, 0), 1);
    expect(test, MUCH_LATER, "");
    CHECK(test, outbook_unpin(&g_book, &digest));
    CHECK(test, !outbook_unpin(&g_book, &digest));
    expect(test, NOW, "D1m");
}

static void t_a_new_use_takes_it_back(ctest_t *test) {
    begin();
    put(1, in_memory, OWNER, 1);
    (void)outbook_done(&g_book, OWNER, NULL, 0);
    use(1, OWNER, 5);
    expect(test, 10, "");
}

static void t_the_marked_one_goes_before_an_older_one(ctest_t *test) {
    outbook_digest keep = outbook_kit_digest(1);
    begin();
    put(1, in_memory, OWNER, 0);
    put(2, in_memory, OWNER, 50);
    (void)outbook_done(&g_book, OWNER, &keep, 1);
    expect(test, 60, "D2m");
}

static void t_a_clock_that_went_back(ctest_t *test) {
    begin();
    put(1, in_memory, OWNER, 5000);
    expect(test, 10, "");
    use(1, OWNER, 100);
    CHECK_EQ_U64(test, find(1)->used_s, 5000);
}

CTEST_SUITE("outbook_owner",
            {"only_the_last_state_stays_when_an_agent_is_done", t_only_the_last_state_stays_when_an_agent_is_done},
            {"what_was_kept_once_goes_when_a_later_list_leaves_it_out", t_what_was_kept_once_goes_when_a_later_list_leaves_it_out},
            {"a_kept_output_goes_after_a_day", t_a_kept_output_goes_after_a_day},
            {"nobody_is_never_done", t_nobody_is_never_done},
            {"what_two_have_used_stays", t_what_two_have_used_stays},
            {"a_second_put_is_a_use", t_a_second_put_is_a_use},
            {"a_forgotten_workspace_goes_after_a_day", t_a_forgotten_workspace_goes_after_a_day},
            {"a_pinned_one_goes_when_it_is_let_go", t_a_pinned_one_goes_when_it_is_let_go},
            {"a_new_use_takes_it_back", t_a_new_use_takes_it_back},
            {"the_marked_one_goes_before_an_older_one", t_the_marked_one_goes_before_an_older_one},
            {"a_clock_that_went_back", t_a_clock_that_went_back})
