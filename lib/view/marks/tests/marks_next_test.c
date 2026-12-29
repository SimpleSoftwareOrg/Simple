#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/base/core/str.h"
#include "lib/view/marks/marks.h"
#include "lib/view/marks/tests/marks_kit.h"

enum { MARKS = 3, NAMES = 3 };

static marks_list g_list;
static marks_fate g_fates[MARKS_MAX];

static void take(const char *first) {
    static marks_parts parts;
    marks_press press = marks_kit_press();
    parts.rows[0] = marks_kit_part(first, "Text", NULL);
    parts.rows[1] = marks_kit_part("card", "Card", NULL);
    parts.rows[2] = marks_kit_part("page", "Column", NULL);
    parts.count = first == NULL ? 0 : 3;
    press.parts = &parts;
    (void)marks_take(&g_list, &press);
}

static uint32_t next_on(const char *const *names, uint32_t count) {
    core_str_t page_names[NAMES];
    memset(&g_list, 0, sizeof g_list);
    take("pay");
    take(NULL);
    take("sum");
    for (uint32_t index = 0; index < count; index++) page_names[index] = core_str_from_cstr(names[index]);
    const marks_names page = {.names = page_names, .count = count};
    return marks_next(&g_list, &page, g_fates);
}

static void check_fates(ctest_t *test, const marks_fate *wanted) {
    for (uint32_t index = 0; index < MARKS; index++) {
        CHECK_EQ_U64(test, g_fates[index].state, wanted[index].state);
        CHECK_EQ_U64(test, g_fates[index].around, wanted[index].around);
    }
}

static void t_a_part_that_has_gone_is_named(ctest_t *test) {
    static const char *const without_pay[] = {"page", "card", "sum"};
    static const char *const without_card[] = {"page", "pay"};
    static const char *const another[] = {"other"};
    static const marks_fate pay_gone[MARKS] = {{MARKS_GONE, 1}, {MARKS_PLACE_ONLY, 0}, {MARKS_STILL_THERE, 0}};
    static const marks_fate sum_gone[MARKS] = {{MARKS_STILL_THERE, 0}, {MARKS_PLACE_ONLY, 0}, {MARKS_GONE, 2}};
    static const marks_fate all_gone[MARKS] = {{MARKS_GONE, 3}, {MARKS_PLACE_ONLY, 0}, {MARKS_GONE, 3}};
    CHECK_EQ_U64(test, next_on(without_pay, 3), 1);
    check_fates(test, pay_gone);
    CHECK_EQ_U64(test, next_on(without_card, 2), 1);
    check_fates(test, sum_gone);
    CHECK_EQ_U64(test, next_on(another, 1), 2);
    check_fates(test, all_gone);
    CHECK_EQ_U64(test, next_on(NULL, 0), 2);
    check_fates(test, all_gone);
}

CTEST_SUITE("marks_next", {"a_part_that_has_gone_is_named", t_a_part_that_has_gone_is_named})
