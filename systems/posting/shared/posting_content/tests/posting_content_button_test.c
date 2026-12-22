#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/foreign/posting_foreign.h"
#include "systems/posting/shared/posting_content/posting_content.h"

static posting_content_state button_state;

static posting_content_button button_of_texts(const char *base, const char *slug) {
    posting_content_button button;
    posting_content_button_of(core_str_from_cstr(base), core_str_from_cstr(slug), &button);
    return button;
}

static bool button_is(const char *base, const char *slug, const char *want) {
    posting_content_button button = button_of_texts(base, slug);
    return button.status == 1 && button.len == strlen(want) && memcmp(button.address, want, button.len) == 0;
}

static uint32_t button_status(const char *base, const char *slug) {
    return button_of_texts(base, slug).status;
}

static void button_fold(uint16_t kind, const void *payload, uint32_t len, uint64_t number) {
    const ev_selector *selector = &posting_content_module.selectors[0];
    ev_head head = {.kind = kind, .len = len, .seq = 1, .cause = number, .time_us = 5000000};
    for (uint16_t index = 0; index < selector->fold_count; index++) {
        if (selector->folds[index].kind == kind) selector->folds[index].fold(&button_state, &head, payload);
    }
}

static void button_slug(const char *slug, uint64_t number) {
    unsigned char room[sizeof(calendar_put_name) + 64];
    calendar_put_name event = {0};
    size_t len = strlen(slug);
    event.event_id[0] = 7;
    memcpy(&event.text_bytes, &len, sizeof event.text_bytes);
    memcpy(room, &event, sizeof event);
    memcpy(room + sizeof event, slug, len);
    button_fold(POSTING_FOREIGN_CALENDAR_EVENT_SLUGGED, room, (uint32_t)sizeof event + event.text_bytes, number);
}

static bool button_slug_held(const char *want) {
    const posting_content_event *held = &button_state.events[0];
    return held->slug_len == strlen(want) && memcmp(held->slug, want, held->slug_len) == 0;
}

static void t_button_is_the_set_address_the_slug_and_a_slash(ctest_t *test) {
    CHECK(test, button_is("https://www.example.test/events/", "gala-02-01",
                          "https://www.example.test/events/gala-02-01/"));
    CHECK(test, button_is("https://example.test/", "a", "https://example.test/a/"));
    CHECK(test, button_is("https://example.test:8443/e/", "a", "https://example.test:8443/e/a/"));
}

static void t_button_without_an_address_is_none(ctest_t *test) {
    CHECK_EQ_U64(test, button_status("", "gala"), 0);
    CHECK_EQ_U64(test, button_status("", ""), 0);
}

static void t_button_refuses_an_address_it_could_leave(ctest_t *test) {
    static const char *const bad[] = {
        "https://example.test", "https://example.test/events", "https://user@example.test/", "https://a:b@example.test/",
        "https://example.test/?page=1/", "https://example.test/?/", "https://example.test/#/", "https://example.test/a\\b/",
        "http://example.test/", "HTTPS://example.test/", "https:///events/", "https://:80/", "https://example.test:/",
        "https://example.test:8x/", "https://example.test:123456/", "https://", "example.test/", "https://exa mple.test/"};
    for (size_t idx = 0; idx < sizeof bad / sizeof bad[0]; idx++) CHECK_EQ_U64(test, button_status(bad[idx], "gala"), 2);
}

static void t_button_refuses_a_slug_outside_small_letters_digits_and_dashes(ctest_t *test) {
    static const char *const bad[] = {"..", "a/b", "../a", "a%2f", "a?b", "a#b", "Gala", "gal\xc3\xa0", "a b", "a_b", "a.b"};
    for (size_t idx = 0; idx < sizeof bad / sizeof bad[0]; idx++) {
        CHECK_EQ_U64(test, button_status("https://example.test/e/", bad[idx]), 4);
    }
    CHECK_EQ_U64(test, button_status("https://example.test/e/", ""), 3);
}

static void t_button_holds_a_slug_of_56_bytes_and_refuses_57(ctest_t *test) {
    static const char base[] = "https://example.test/aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa/";
    char slug[58];
    memset(slug, 'a', sizeof slug);
    slug[56] = 0;
    CHECK_EQ_U64(test, strlen(base), 64);
    CHECK_EQ_U64(test, button_of_texts(base, slug).len, 121);
    slug[56] = 'a';
    slug[57] = 0;
    CHECK_EQ_U64(test, button_status("https://example.test/", slug), 4);
}

static void t_button_slug_is_the_one_with_the_highest_source_number(ctest_t *test) {
    memset(&button_state, 0, sizeof button_state);
    button_slug("second", 2000);
    button_slug("first", 1000);
    CHECK(test, button_slug_held("second"));
    button_slug("third", 3000);
    CHECK(test, button_slug_held("third"));
}

static void t_button_slug_of_57_bytes_is_not_stored(ctest_t *test) {
    char slug[58];
    memset(slug, 'a', sizeof slug);
    slug[57] = 0;
    memset(&button_state, 0, sizeof button_state);
    button_slug("kept", 1000);
    button_slug(slug, 2000);
    CHECK(test, button_slug_held("kept"));
    CHECK_EQ_U64(test, button_state.unapplied, 1);
}

static void t_button_slug_is_forgotten_when_the_event_is_removed(ctest_t *test) {
    calendar_drop_event drop = {0};
    drop.event_id[0] = 7;
    memset(&button_state, 0, sizeof button_state);
    button_slug("gone", 1000);
    button_fold(POSTING_FOREIGN_CALENDAR_EVENT_REMOVED, &drop, sizeof drop, 2000);
    CHECK_EQ_U64(test, button_state.events[0].used, 0);
    button_slug("older", 1500);
    CHECK_EQ_U64(test, button_state.events[0].used, 0);
}

CTEST_SUITE("posting_content_button",
            {"is_the_set_address_the_slug_and_a_slash", t_button_is_the_set_address_the_slug_and_a_slash},
            {"without_an_address_is_none", t_button_without_an_address_is_none},
            {"refuses_an_address_it_could_leave", t_button_refuses_an_address_it_could_leave},
            {"refuses_a_slug_outside_small_letters_digits_and_dashes",
             t_button_refuses_a_slug_outside_small_letters_digits_and_dashes},
            {"holds_a_slug_of_56_bytes_and_refuses_57", t_button_holds_a_slug_of_56_bytes_and_refuses_57},
            {"slug_is_the_one_with_the_highest_source_number", t_button_slug_is_the_one_with_the_highest_source_number},
            {"slug_of_57_bytes_is_not_stored", t_button_slug_of_57_bytes_is_not_stored},
            {"slug_is_forgotten_when_the_event_is_removed", t_button_slug_is_forgotten_when_the_event_is_removed})
