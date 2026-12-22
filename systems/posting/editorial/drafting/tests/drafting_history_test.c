#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/editorial/drafting/tests/drafting_bench.h"
#include "systems/posting/editorial/drafting/tests/drafting_evict_kit.h"

enum { HISTORY_NOW_S = 1800000000, HISTORY_EVENTS = 601, HISTORY_NEAR = 580 };

static drafting_state history_before;

static bool history_open(bool with_route) {
    drafting_bench_route route = {.route_id = 1, .channel = 1, .brand = 1, .kind_mask = 1, .enabled = 1, .lang = "en"};
    if (!drafting_bench_open()) return false;
    if (!with_route) return true;
    return drafting_bench_enable_channel(1, 1, "one") == EVTEST_OK && drafting_bench_set_route(&route) == EVTEST_OK;
}

static void history_at(int64_t time_s) {
    drafting_bench_set_time(time_s);
    drafting_bench_set_source((uint64_t)time_s);
}

static evtest_rc history_set(uint32_t number, int64_t start_utc, uint8_t status, int64_t time_s) {
    calendar_event_set event = {.start_utc = start_utc, .end_utc = start_utc + 3600, .brand = 1};
    event.status = status;
    drafting_evict_id(event.event_id, number);
    history_at(time_s);
    return drafting_bench_put_event(&event);
}

static evtest_rc history_details(uint32_t number, const char *text, int64_t price) {
    drafting_bench_content content = {.djs = text, .description_en = text};
    calendar_ticket_row ticket = {.price = price, .en_len = 4, .name_en = "Door"};
    static calendar_image_row image = {.var_len = 5, .url_len = 24, .variant = "cover", .url = "https://img.example.org/"};
    uint8_t event_id[16];
    drafting_evict_id(event_id, number);
    image.order = (uint16_t)(price & 0xFF);
    if (drafting_bench_put_name(event_id, text) != EVTEST_OK) return EVTEST_ARG;
    if (drafting_bench_put_slug(event_id, text) != EVTEST_OK) return EVTEST_ARG;
    if (drafting_bench_put_content(event_id, &content) != EVTEST_OK) return EVTEST_ARG;
    if (drafting_bench_put_tickets(event_id, &ticket, 1, 0) != EVTEST_OK) return EVTEST_ARG;
    return drafting_bench_put_images(event_id, &image, 1, 0);
}

static void t_older_facts_of_all_seven_kinds_do_nothing(ctest_t *test) {
    uint8_t event_id[16];
    drafting_evict_id(event_id, 1);
    CHECK(test, history_open(true));
    CHECK_EQ_I64(test, history_set(1, HISTORY_NOW_S + 86400, DRAFTING_STATUS_PUBLISHED, HISTORY_NOW_S), EVTEST_OK);
    CHECK_EQ_I64(test, history_details(1, "Evening", 20), EVTEST_OK);
    CHECK(test, drafting_bench_fold_emitted_drafts());
    drafting_bench_forget();
    history_before = *drafting_bench_state();
    CHECK_EQ_I64(test, history_set(1, HISTORY_NOW_S + 90000, DRAFTING_STATUS_PUBLISHED, HISTORY_NOW_S - 1), EVTEST_OK);
    CHECK_EQ_I64(test, history_details(1, "Older", 10), EVTEST_OK);
    CHECK_EQ_I64(test, history_set(1, HISTORY_NOW_S + 86400, DRAFTING_STATUS_CANCELLED, HISTORY_NOW_S - 1), EVTEST_OK);
    CHECK_EQ_I64(test, history_set(1, HISTORY_NOW_S + 86400, DRAFTING_STATUS_HIDDEN, 0), EVTEST_OK);
    CHECK_EQ_I64(test, memcmp(&history_before, drafting_bench_state(), sizeof history_before), 0);
    CHECK_EQ_I64(test, drafting_bench_remove_event(event_id), EVTEST_OK);
    CHECK_EQ_U64(test, drafting_bench_total(), 0);
    history_before.times = drafting_bench_state()->times;
    CHECK_EQ_I64(test, memcmp(&history_before, drafting_bench_state(), sizeof history_before), 0);
}

static uint32_t history_scattered(uint32_t index) {
    return (index * 229u) % HISTORY_EVENTS;
}

static int64_t history_start_of(uint32_t number) {
    return HISTORY_NOW_S + ((int64_t)number - 591) * 86400 + 3600;
}

static bool history_has_details(uint32_t number) {
    return number >= HISTORY_NEAR || number % 8u == 0;
}

static bool history_deliver_all(void) {
    static const uint8_t statuses[3] = {DRAFTING_STATUS_PUBLISHED, DRAFTING_STATUS_CANCELLED, DRAFTING_STATUS_HIDDEN};
    for (uint32_t index = 0; index < HISTORY_EVENTS; index++) {
        uint32_t number = history_scattered(index);
        int64_t time_s = HISTORY_NOW_S - 90000 + (int64_t)history_scattered(index * 7u);
        if (history_set(number, history_start_of(number), DRAFTING_STATUS_PUBLISHED, time_s) != EVTEST_OK) return false;
        if (history_has_details(number) && history_details(number, "Evening", 20) != EVTEST_OK) return false;
        if (history_set(number, history_start_of(number), statuses[number % 3u], time_s) != EVTEST_OK) return false;
    }
    return true;
}

static bool history_posts_of_a_person(void) {
    editorial_post_drafted post = {.revision = 1, .channel = 1, .brand = 1, .lang = {'e', 'n'},
                                   .origin = EDITORIAL_ORIGIN_PERSON};
    drafting_bench_set_time(HISTORY_NOW_S);
    for (uint32_t number = HISTORY_NEAR; number < HISTORY_EVENTS; number++) {
        drafting_evict_id(post.event_id, number);
        drafting_evict_id(post.post_id, number);
        post.event_start_utc = history_start_of(number);
        if (drafting_bench_fold(EDITORIAL_POST_DRAFTED, &post, sizeof post, true) != EVTEST_OK) return false;
    }
    return true;
}

static void t_whole_history_without_a_route_emits_nothing(ctest_t *test) {
    CHECK(test, history_open(false));
    drafting_bench_set_time(HISTORY_NOW_S);
    CHECK_EQ_I64(test, drafting_bench_tick(HISTORY_NOW_S), EVTEST_OK);
    CHECK_EQ_I64(test, history_set(700, HISTORY_NOW_S - 86400 * 900, DRAFTING_STATUS_PUBLISHED, HISTORY_NOW_S), EVTEST_OK);
    drafting_bench_forget();
    CHECK(test, history_posts_of_a_person());
    CHECK(test, history_deliver_all());
    CHECK_EQ_U64(test, drafting_bench_count(EDITORIAL_CLOCK_WAKE), 1);
    CHECK_EQ_U64(test, drafting_bench_total(), 1);
    CHECK_EQ_U64(test, drafting_unapplied_count(drafting_bench_state()), 0);
    for (uint32_t number = 591; number < HISTORY_EVENTS; number++) {
        CHECK(test, drafting_evict_holds(drafting_bench_state(), number));
    }
    drafting_bench_set_time(HISTORY_NOW_S + 60);
    CHECK_EQ_I64(test, drafting_bench_tick(HISTORY_NOW_S + 60), EVTEST_OK);
    CHECK_EQ_U64(test, drafting_bench_count(EDITORIAL_DRAFT_WANTED), 0);
    CHECK_EQ_U64(test, drafting_bench_count(EDITORIAL_WITHDRAW_WANTED), 0);
}

static uint32_t history_ticks(uint32_t count) {
    for (uint32_t second = 1; second <= count; second++) {
        uint32_t before = drafting_bench_count(EDITORIAL_DRAFT_WANTED);
        drafting_bench_set_time(HISTORY_NOW_S + (int64_t)second);
        if (drafting_bench_tick(HISTORY_NOW_S + second) != EVTEST_OK) return UINT32_MAX;
        if (drafting_bench_count(EDITORIAL_DRAFT_WANTED) != before && !drafting_bench_fold_emitted_drafts()) return UINT32_MAX;
    }
    return drafting_bench_count(EDITORIAL_DRAFT_WANTED);
}

static void t_history_with_a_route_waits_for_the_tick(ctest_t *test) {
    CHECK(test, history_open(true));
    drafting_bench_set_time(HISTORY_NOW_S);
    CHECK_EQ_I64(test, drafting_bench_tick(HISTORY_NOW_S), EVTEST_OK);
    drafting_bench_forget();
    CHECK(test, history_deliver_all());
    CHECK_EQ_U64(test, drafting_bench_count(EDITORIAL_DRAFT_WANTED), 0);
    CHECK(test, drafting_bench_count(EDITORIAL_CLOCK_WAKE) >= 1);
    CHECK_EQ_U64(test, drafting_bench_total(), drafting_bench_count(EDITORIAL_CLOCK_WAKE));
    CHECK_EQ_U64(test, history_ticks(5), 4);
}

static void t_ended_history_with_a_route_drafts_nothing(ctest_t *test) {
    CHECK(test, history_open(true));
    drafting_bench_set_time(HISTORY_NOW_S);
    CHECK_EQ_I64(test, drafting_bench_tick(HISTORY_NOW_S), EVTEST_OK);
    drafting_bench_forget();
    for (uint32_t number = 1; number <= 100; number++) {
        int64_t start_utc = HISTORY_NOW_S - 864000 + (int64_t)number;
        CHECK_EQ_I64(test, history_set(number, start_utc, DRAFTING_STATUS_PUBLISHED, start_utc - 86400), EVTEST_OK);
        CHECK_EQ_I64(test, history_details(number, "Evening", 20), EVTEST_OK);
    }
    CHECK_EQ_U64(test, drafting_bench_count(EDITORIAL_CLOCK_WAKE), 1);
    CHECK_EQ_U64(test, drafting_bench_total(), 1);
    CHECK_EQ_U64(test, history_ticks(3), 0);
}

static void history_check_wrong_times(ctest_t *test, uint32_t wrong_times, uint32_t drafts) {
    CHECK(test, history_open(true));
    for (uint32_t count = 0; count < wrong_times; count++) {
        int64_t wrong_s = 4000000000 + (int64_t)count;
        CHECK_EQ_I64(test, history_set(1, HISTORY_NOW_S - 86400, DRAFTING_STATUS_PUBLISHED, wrong_s), EVTEST_OK);
    }
    CHECK_EQ_U64(test, history_ticks(1), 0);
    for (uint32_t number = 2; number <= 200; number++) {
        int64_t start_utc = HISTORY_NOW_S - 864000 * 200 + (int64_t)number * 3600;
        CHECK_EQ_I64(test, history_set(number, start_utc, DRAFTING_STATUS_PUBLISHED, start_utc), EVTEST_OK);
    }
    CHECK_EQ_I64(test, history_set(300, HISTORY_NOW_S + 86400, DRAFTING_STATUS_PUBLISHED, HISTORY_NOW_S + 1), EVTEST_OK);
    CHECK_EQ_I64(test, history_details(300, "Evening", 20), EVTEST_OK);
    CHECK(test, drafting_evict_holds(drafting_bench_state(), 300));
    CHECK_EQ_U64(test, history_ticks(3), drafts);
}

static void t_one_far_future_record_time_leaves_new_facts_new(ctest_t *test) {
    history_check_wrong_times(test, 1, 3);
}

static void t_two_far_future_record_times_do_not_stop_drafts(ctest_t *test) {
    history_check_wrong_times(test, 2, 3);
}

CTEST_SUITE("drafting_history",
            {"older_facts_of_all_seven_kinds_do_nothing", t_older_facts_of_all_seven_kinds_do_nothing},
            {"whole_history_without_a_route_emits_nothing", t_whole_history_without_a_route_emits_nothing},
            {"history_with_a_route_waits_for_the_tick", t_history_with_a_route_waits_for_the_tick},
            {"ended_history_with_a_route_drafts_nothing", t_ended_history_with_a_route_drafts_nothing},
            {"one_far_future_record_time_leaves_new_facts_new", t_one_far_future_record_time_leaves_new_facts_new},
            {"two_far_future_record_times_do_not_stop_drafts", t_two_far_future_record_times_do_not_stop_drafts})
