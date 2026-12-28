#include <string.h>

#include "drafting_history_helpers.h"
#include "systems/posting/editorial/drafting/tests/drafting_evict_kit.h"

static drafting_state history_checked;

bool history_open(bool with_route) {
    drafting_bench_route route = {.route_id = 1, .channel = 1, .brand = 1, .kind_mask = 1, .enabled = 1, .lang = "en"};
    if (!drafting_bench_open()) return false;
    if (!with_route) return true;
    return drafting_bench_enable_channel(1, 1, "one") == EVTEST_OK && drafting_bench_set_route(&route) == EVTEST_OK;
}

void history_at(int64_t time_s) {
    drafting_bench_set_time(time_s);
    drafting_bench_set_source((uint64_t)time_s);
}

evtest_rc history_set(uint32_t number, int64_t start_utc, uint8_t status, int64_t time_s) {
    calendar_event_set event = {.start_utc = start_utc, .end_utc = start_utc + 3600, .brand = 1};
    event.status = status;
    drafting_evict_id(event.event_id, number);
    history_at(time_s);
    return drafting_bench_put_event(&event);
}

evtest_rc history_details(uint32_t number, const char *text, int64_t price) {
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

static uint32_t history_scattered(uint32_t index) {
    return (index * 229u) % HISTORY_EVENTS;
}

static int64_t history_start_of(uint32_t number) {
    return HISTORY_NOW_S + ((int64_t)number - 591) * 86400 + 3600;
}

static bool history_has_details(uint32_t number) {
    return number >= HISTORY_NEAR || number % 8u == 0;
}

bool history_deliver_range(uint32_t first, uint32_t limit) {
    static const uint8_t statuses[3] = {DRAFTING_STATUS_PUBLISHED, DRAFTING_STATUS_CANCELLED, DRAFTING_STATUS_HIDDEN};
    for (uint32_t index = first; index < limit; index++) {
        uint32_t number = history_scattered(index);
        int64_t time_s = HISTORY_NOW_S - 90000 + (int64_t)history_scattered(index * 7u);
        if (history_set(number, history_start_of(number), DRAFTING_STATUS_PUBLISHED, time_s) != EVTEST_OK) return false;
        if (history_has_details(number) && history_details(number, "Evening", 20) != EVTEST_OK) return false;
        if (history_set(number, history_start_of(number), statuses[number % 3u], time_s) != EVTEST_OK) return false;
    }
    return true;
}

bool history_posts_of_a_person(void) {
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

bool history_fold_wake(uint32_t after_s, uint32_t from_s) {
    clock_wake wake = {.after_s = after_s, .from_s = from_s};
    return drafting_bench_fold(EDITORIAL_CLOCK_WAKE, &wake, sizeof wake, false) == EVTEST_OK;
}

static bool history_cheap_plain_setup(void) {
    drafting_bench_set_time(HISTORY_NOW_S);
    if (drafting_bench_tick(HISTORY_NOW_S) != EVTEST_OK) return false;
    if (history_set(700, HISTORY_NOW_S - 86400 * 900, DRAFTING_STATUS_PUBLISHED, HISTORY_NOW_S) != EVTEST_OK) return false;
    drafting_bench_forget();
    return history_posts_of_a_person();
}

static bool history_cheap_route_setup(void) {
    drafting_bench_route route = {.route_id = 1, .channel = 1, .brand = 1, .kind_mask = 1, .enabled = 1, .lang = "en"};
    if (drafting_bench_enable_channel(1, 1, "one") != EVTEST_OK) return false;
    if (drafting_bench_set_route(&route) != EVTEST_OK) return false;
    if (!history_fold_wake(1u, 0u)) return false;
    drafting_bench_set_time(HISTORY_NOW_S);
    if (drafting_bench_tick(HISTORY_NOW_S) != EVTEST_OK) return false;
    if (!history_fold_wake(3600u, HISTORY_NOW_S)) return false;
    drafting_bench_forget();
    return true;
}

bool history_cheap_prefix(bool with_route, uint32_t limit) {
    if (!drafting_bench_open()) return false;
    drafting_bench_set_fold_only(true);
    if (with_route) {
        if (!history_cheap_route_setup()) return false;
    } else if (!history_cheap_plain_setup()) {
        return false;
    }
    if (!history_deliver_range(0u, limit)) return false;
    return history_fold_wake(1u, 0u);
}

static bool history_checked_setup(bool with_route) {
    if (!history_open(with_route)) return false;
    drafting_bench_set_time(HISTORY_NOW_S);
    if (drafting_bench_tick(HISTORY_NOW_S) != EVTEST_OK) return false;
    if (with_route) return true;
    return history_set(700, HISTORY_NOW_S - 86400 * 900, DRAFTING_STATUS_PUBLISHED, HISTORY_NOW_S) == EVTEST_OK;
}

static bool history_start_at(bool with_route, uint32_t first) {
    if (first > 0u) return history_cheap_prefix(with_route, first);
    if (!history_checked_setup(with_route)) return false;
    drafting_bench_forget();
    return with_route || history_posts_of_a_person();
}

bool history_play(bool with_route, uint32_t first, uint32_t limit) {
    if (!history_start_at(with_route, first)) return false;
    drafting_bench_set_fold_only(false);
    drafting_bench_forget();
    return history_deliver_range(first, limit);
}

bool history_matches_full(bool with_route, uint32_t limit) {
    if (!history_cheap_prefix(with_route, limit)) return false;
    drafting_bench_set_fold_only(false);
    return memcmp(&history_checked, drafting_bench_state(), sizeof history_checked) == 0;
}

void history_part_start(ctest_t *test, bool with_route, uint32_t first, uint32_t limit) {
    CHECK(test, history_play(with_route, first, limit));
    CHECK_EQ_U64(test, drafting_bench_count(EDITORIAL_DRAFT_WANTED), 0u);
    CHECK_EQ_U64(test, drafting_unapplied_count(drafting_bench_state()), 0u);
    history_checked = *drafting_bench_state();
}

uint32_t history_ticks(uint32_t count) {
    for (uint32_t second = 1; second <= count; second++) {
        uint32_t before = drafting_bench_count(EDITORIAL_DRAFT_WANTED);
        drafting_bench_set_time(HISTORY_NOW_S + (int64_t)second);
        if (drafting_bench_tick(HISTORY_NOW_S + second) != EVTEST_OK) return UINT32_MAX;
        if (drafting_bench_count(EDITORIAL_DRAFT_WANTED) != before && !drafting_bench_fold_emitted_drafts()) return UINT32_MAX;
    }
    return drafting_bench_count(EDITORIAL_DRAFT_WANTED);
}
