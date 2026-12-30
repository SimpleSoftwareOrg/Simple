#include <string.h>

#include "ctest/ctest.h"
#include "lib/mod/switches/tests/switches_bench.h"
#include "lib/mod/switches/tests/switches_closed.h"

enum { EXAMPLES = 3, CENTS_AT = 8, LESS_AT = 12 };

static const switches_shop_ordered asked[EXAMPLES] = {
    {.customer = SWITCHES_BENCH_PERSON, .country = 826}, {.customer = 0}, {.customer = 1, .country = 250}};
static switches_shop_priced before[EXAMPLES];
static switches_example list[EXAMPLES];
static switches_book book;
static unsigned char answer[64];

static uint32_t run_shop(const switches_app *app, const switches_example *example) {
    ev_head head;
    const unsigned char *payload = NULL;
    evtest_kit *kit = switches_bench_kit();
    if (evtest_kit_preset(kit, "switches.book", app->book, sizeof *app->book) != EVTEST_OK) return UINT32_MAX;
    if (switches_bench_step(SWITCHES_SHOP_ORDERED, example->asked, example->asked_bytes) != EVTEST_OK) return UINT32_MAX;
    if (!evtest_output(&kit->bench, 0, &head, &payload) || head.len > app->room) return UINT32_MAX;
    memcpy(app->answer, payload, head.len);
    memset(app->answer, 0, sizeof(uint64_t));
    return head.len;
}

static const switches_app shop = {.run = run_shop, .book = &book, .answer = answer, .room = sizeof answer};
static const switches_examples recorded = {.list = list, .count = EXAMPLES};

static bool open_with_the_switch_on(void) {
    if (!switches_bench_open(&switches_bench_table) || !switches_bench_set("cheaper_tea", SWITCHES_ALL, 0, 0)) return false;
    for (uint32_t index = 0; index < EXAMPLES; index++) {
        before[index] = (switches_shop_priced){.cents = SWITCHES_SHOP_PRICE};
        list[index] = (switches_example){.asked = &asked[index], .answer = &before[index],
                                         .asked_bytes = sizeof asked[index], .answer_bytes = sizeof before[index]};
    }
    book = *switches_bench_book();
    return true;
}

static switches_proof prove(const char *name, switches_difference *difference) {
    return switches_closed(&shop, core_str_from_cstr(name), &recorded, difference);
}

static void t_closed_means_the_same_bytes(ctest_t *test) {
    switches_difference difference;
    CHECK(test, open_with_the_switch_on());
    CHECK_EQ_I64(test, prove("cheaper_tea", &difference), SWITCHES_CLOSED_PROVEN);
    switches_shop_plant_leak(true);
    CHECK_EQ_I64(test, prove("cheaper_tea", &difference), SWITCHES_CLOSED_DIFFERS);
    CHECK_EQ_U64(test, difference.example, 0);
    CHECK_EQ_U64(test, difference.byte, LESS_AT);
}

static void t_the_last_example_counts_too(ctest_t *test) {
    switches_difference difference;
    CHECK(test, open_with_the_switch_on());
    before[EXAMPLES - 1].cents ^= 1u;
    CHECK_EQ_I64(test, prove("cheaper_tea", &difference), SWITCHES_CLOSED_DIFFERS);
    CHECK_EQ_U64(test, difference.example, EXAMPLES - 1);
    CHECK_EQ_U64(test, difference.byte, CENTS_AT);
}

static void t_a_longer_or_shorter_answer_differs(ctest_t *test) {
    static const unsigned char longer[sizeof before[0] + 1] = {[CENTS_AT] = 0xE8, [CENTS_AT + 1] = 3};
    switches_difference difference;
    CHECK(test, open_with_the_switch_on());
    list[1] = (switches_example){.asked = &asked[1], .answer = longer, .asked_bytes = sizeof asked[1], .answer_bytes = sizeof longer};
    CHECK_EQ_I64(test, prove("cheaper_tea", &difference), SWITCHES_CLOSED_DIFFERS);
    CHECK(test, difference.example == 1 && difference.byte == sizeof before[0]);
    list[1].answer_bytes = sizeof before[0] - 1;
    CHECK_EQ_I64(test, prove("cheaper_tea", &difference), SWITCHES_CLOSED_DIFFERS);
    CHECK(test, difference.example == 1 && difference.byte == sizeof before[0] - 1);
}

static void t_nothing_is_proven_without_a_closed_switch_and_an_example(ctest_t *test) {
    const switches_examples none = {.list = list, .count = 0};
    switches_difference difference;
    CHECK(test, open_with_the_switch_on());
    CHECK_EQ_I64(test, prove("no_such_switch", &difference), SWITCHES_CLOSED_UNKNOWN_NAME);
    CHECK_EQ_I64(test, prove("door_sign", &difference), SWITCHES_CLOSED_STARTS_ON);
    book.entries[0].absent = true;
    CHECK_EQ_I64(test, prove("cheaper_tea", &difference), SWITCHES_CLOSED_UNKNOWN_NAME);
    book.entries[0].absent = false;
    CHECK_EQ_I64(test, switches_closed(&shop, core_str_from_cstr("cheaper_tea"), &none, &difference), SWITCHES_CLOSED_NO_EXAMPLE);
}

CTEST_SUITE("switches_closed",
            {"closed_means_the_same_bytes", t_closed_means_the_same_bytes},
            {"the_last_example_counts_too", t_the_last_example_counts_too},
            {"a_longer_or_shorter_answer_differs", t_a_longer_or_shorter_answer_differs},
            {"nothing_is_proven_without_a_closed_switch_and_an_example", t_nothing_is_proven_without_a_closed_switch_and_an_example})
