#include <string.h>

#include "ctest/ctest.h"
#include "lib/drv/pageread/tests/kit.h"

typedef struct fill_event {
    uint32_t place;
    uint32_t reserved;
    uint64_t request_num;
} fill_event;

static const char fill_url[] = "https://form.test.example/new";
static pageread_question fill_asked;
static char fill_lines[2][PAGEREAD_QUESTION_CAP];

static void fill_from_place(void *context, const evhost_delivery *event, pageread_question *question) {
    fill_event numbers;
    memcpy(&numbers, event->payload, sizeof numbers);
    *question = *(const pageread_question *)context;
    memcpy(question->bytes, &numbers.request_num, sizeof numbers.request_num);
    if (numbers.place != 0u) {
        question->len = sizeof numbers.request_num;
    }
}

static const pageread_fill_ops fill_from_place_ops = {fill_from_place};

static bool fill_start(bool with_fill) {
    static kit_ask ask;
    pageread_kit_reset();
    if (!pageread_kit_start()) {
        return false;
    }
    ask = pageread_kit_question(PAGEREAD_KIND_READY, PAGETREE_ROLE_ENTRY, "Title");
    fill_asked.len = pageread_kit_wire(&ask, 7u, fill_asked.bytes);
    pageread_kit.driver.config.fill = with_fill ? &fill_from_place_ops : NULL;
    pageread_kit.driver.config.fill_context = with_fill ? &fill_asked : NULL;
    return true;
}

static uint8_t fill_outcome(void) {
    pageread_kit_turn();
    (void)pageread_kit_run();
    (void)pageread_kit_say_page(pageread_kit_number(), fill_url,
                                pageread_kit_item("entry", "Title", "10,60,200,30", ""));
    pageread_kit_turn();
    (void)pageread_kit_run();
    return pageread_kit_state()->count == 1u ? pageread_kit_last()->outcome : 0u;
}

static void t_both_ways_ask_the_same(ctest_t *test) {
    fill_event event = {.request_num = 7u};
    CHECK(test, fill_start(false));
    CHECK(test, pageread_kit_deliver(KIT_OUT_WANTED, fill_asked.bytes, fill_asked.len, false));
    uint8_t direct = fill_outcome();
    CHECK_EQ_U64(test, pageread_kit_last()->request_num, 7u);
    (void)strncpy(fill_lines[0], readsim_last_question(&pageread_kit.reader), PAGEREAD_QUESTION_CAP - 1u);
    CHECK(test, fill_start(true));
    CHECK(test, pageread_kit_deliver(KIT_OUT_WANTED, &event, sizeof event, false));
    CHECK_EQ_U64(test, fill_outcome(), direct);
    CHECK_EQ_U64(test, pageread_kit_last()->request_num, 7u);
    (void)strncpy(fill_lines[1], readsim_last_question(&pageread_kit.reader), PAGEREAD_QUESTION_CAP - 1u);
    CHECK(test, strstr(fill_lines[0], "Title") != NULL);
    CHECK(test, strcmp(fill_lines[0], fill_lines[1]) == 0);
}

static void t_without_it_numbers_alone_are_refused(ctest_t *test) {
    fill_event event = {.request_num = 7u};
    CHECK(test, fill_start(false));
    CHECK(test, pageread_kit_deliver(KIT_OUT_WANTED, &event, sizeof event, false));
    CHECK_EQ_U64(test, fill_outcome(), PAGEREAD_BAD_REQUEST);
}

static void t_a_place_it_does_not_know_is_refused_by_number(ctest_t *test) {
    fill_event event = {.place = 1u, .request_num = 9u};
    CHECK(test, fill_start(true));
    CHECK(test, pageread_kit_deliver(KIT_OUT_WANTED, &event, sizeof event, false));
    CHECK_EQ_U64(test, fill_outcome(), PAGEREAD_BAD_REQUEST);
    CHECK_EQ_U64(test, pageread_kit_last()->request_num, 9u);
}

static void t_after_a_restart_nothing_is_asked(ctest_t *test) {
    fill_event event = {.request_num = 9u};
    CHECK(test, fill_start(true));
    CHECK(test, pageread_kit_deliver(KIT_OUT_WANTED, &event, sizeof event, true));
    CHECK_EQ_U64(test, fill_outcome(), PAGEREAD_SILENT);
    CHECK_EQ_U64(test, pageread_kit_last()->request_num, 9u);
}

static void t_the_filled_question_is_wiped(ctest_t *test) {
    static const pageread_question wiped;
    fill_event event = {.request_num = 7u};
    CHECK(test, fill_start(true));
    CHECK(test, pageread_kit_deliver(KIT_OUT_WANTED, &event, sizeof event, false));
    CHECK_EQ_MEM(test, &pageread_kit.driver.filled, sizeof wiped, &wiped, sizeof wiped);
}

CTEST_SUITE("pageread_fill",
            {"both_ways_ask_the_same", t_both_ways_ask_the_same},
            {"without_it_numbers_alone_are_refused", t_without_it_numbers_alone_are_refused},
            {"a_place_it_does_not_know_is_refused_by_number", t_a_place_it_does_not_know_is_refused_by_number},
            {"after_a_restart_nothing_is_asked", t_after_a_restart_nothing_is_asked},
            {"the_filled_question_is_wiped", t_the_filled_question_is_wiped})
