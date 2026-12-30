#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/foreign/posting_foreign.h"
#include "systems/posting/shared/posting_content/posting_content.h"
#include "systems/posting/shared/posting_pictures/tests/posting_pictures_kit.h"

static posting_content_state since_state;
static uint64_t since_seq;
static uint8_t since_post[EDITORIAL_ID_BYTES];
static uint32_t since_revision;
static const char SINCE_A[] = "https://store.example/a.jpg";
static const char SINCE_B[] = "https://store.example/b.jpg";
static const char SINCE_C[] = "https://store.example/c.jpg";
static const char SINCE_D[] = "https://store.example/d.jpg";
static const char SINCE_E[] = "https://store.example/e.jpg";

static void since_fold(uint16_t kind, int64_t at_s, const void *payload, uint32_t len) {
    const ev_selector *selector = &posting_content_module.selectors[0];
    ev_head head = {.len = len, .kind = kind, .time_us = at_s * 1000000, .seq = ++since_seq};
    for (uint16_t index = 0; index < selector->fold_count; index++) {
        const ev_fold *fold = &selector->folds[index];
        if (fold->kind == kind && len >= fold->least) fold->fold(&since_state, &head, payload);
    }
}

static void since_open(void) {
    memset(&since_state, 0, sizeof since_state);
    memset(since_post, 7, sizeof since_post);
    since_seq = 0;
}

static void since_draft(int64_t at_s, const uint8_t event_id[EDITORIAL_ID_BYTES], uint32_t revision) {
    static _Alignas(8) unsigned char room[sizeof(editorial_post_drafted) + 7];
    editorial_post_drafted fact = {.revision = revision, .text_bytes = 7, .channel = 1, .brand = 1, .image_count = 1,
                                   .lang = {'e', 'n'}, .images = "square"};
    memcpy(fact.post_id, since_post, sizeof since_post);
    memcpy(fact.event_id, event_id, sizeof fact.event_id);
    memcpy(room, &fact, sizeof fact);
    memcpy(room + sizeof fact, "Evening", 7);
    since_revision = revision;
    since_fold(EDITORIAL_POST_DRAFTED, at_s, room, sizeof room);
}

static void since_yes(int64_t at_s) {
    editorial_post_approved fact = {.revision = since_revision, .person = 1};
    memcpy(fact.post_id, since_post, sizeof since_post);
    since_fold(EDITORIAL_POST_APPROVED, at_s, &fact, sizeof fact);
}

static void since_list_of(int64_t at_s, const uint8_t event_id[EDITORIAL_ID_BYTES], const char *square, const char *wide) {
    static pictures_kit_list list;
    uint16_t kind = posting_approval_has_no_event(event_id) ? EDITORIAL_POST_IMAGES_SET
                                                            : POSTING_FOREIGN_CALENDAR_EVENT_IMAGES_SET;
    pictures_kit_start(&list, event_id);
    if (square != NULL) pictures_kit_add(&list, "square", square);
    if (wide != NULL) pictures_kit_add(&list, "wide", wide);
    since_fold(kind, at_s, list.bytes, list.len);
}

static void since_list(int64_t at_s, const uint8_t event_id[EDITORIAL_ID_BYTES], const char *square) {
    since_list_of(at_s, event_id, square, NULL);
}

static int64_t since_now(void) {
    return posting_content_since(&since_state, since_post);
}

static void since_start(uint8_t event_id[EDITORIAL_ID_BYTES], bool has_event) {
    pictures_kit_id(event_id, 1, has_event);
    since_open();
    since_list(500, event_id, SINCE_A);
    since_draft(1000, event_id, 1);
}

static void since_only_a_yes_gives_a_moment(ctest_t *test, bool has_event) {
    uint8_t event_id[EDITORIAL_ID_BYTES];
    since_start(event_id, has_event);
    CHECK_EQ_I64(test, since_now(), 0);
    since_yes(2000);
    CHECK_EQ_I64(test, since_now(), 999);
    since_draft(3000, event_id, 2);
    CHECK_EQ_I64(test, since_now(), 0);
    since_yes(3500);
    CHECK_EQ_I64(test, since_now(), 2999);
}

static void since_an_unused_picture_moves_nothing(ctest_t *test, bool has_event) {
    uint8_t event_id[EDITORIAL_ID_BYTES];
    since_start(event_id, has_event);
    since_yes(2000);
    since_list_of(3000, event_id, SINCE_A, SINCE_B);
    CHECK_EQ_I64(test, since_now(), 999);
    since_yes(4000);
    CHECK_EQ_I64(test, since_now(), 999);
}

static void since_an_unused_picture_before_the_yes(ctest_t *test, bool has_event) {
    uint8_t event_id[EDITORIAL_ID_BYTES];
    since_start(event_id, has_event);
    since_list_of(3000, event_id, SINCE_A, SINCE_B);
    since_yes(4000);
    CHECK_EQ_I64(test, since_now(), 999);
}

static void since_yes_gives(ctest_t *test, int64_t at_s, int64_t expected) {
    since_yes(at_s);
    CHECK_EQ_I64(test, since_now(), expected);
}

static void since_the_yes_holds_its_moment(ctest_t *test, bool has_event) {
    uint8_t event_id[EDITORIAL_ID_BYTES];
    since_start(event_id, has_event);
    since_yes_gives(test, 2000, 999);
    since_list(3000, event_id, SINCE_B);
    CHECK_EQ_I64(test, since_now(), 999);
    since_yes_gives(test, 5000, 2999);
    since_list(6000, event_id, SINCE_A);
    CHECK_EQ_I64(test, since_now(), 2999);
    since_yes_gives(test, 7000, 999);
}

static void since_going_back_brings_the_first_moment(ctest_t *test, bool has_event) {
    uint8_t event_id[EDITORIAL_ID_BYTES];
    since_start(event_id, has_event);
    since_list(3000, event_id, SINCE_B);
    since_list(4000, event_id, SINCE_A);
    since_yes_gives(test, 5000, 999);
    since_list(6000, event_id, SINCE_B);
    since_yes_gives(test, 7000, 2999);
}

static void since_every_set_is_remembered(ctest_t *test, bool has_event) {
    uint8_t event_id[EDITORIAL_ID_BYTES];
    since_start(event_id, has_event);
    since_list(3000, event_id, SINCE_B);
    since_list(4000, event_id, SINCE_C);
    since_list(5000, event_id, SINCE_B);
    since_yes_gives(test, 6000, 2999);
}

static void since_no_address_is_a_set(ctest_t *test, bool has_event) {
    uint8_t event_id[EDITORIAL_ID_BYTES];
    since_start(event_id, has_event);
    since_list(3000, event_id, NULL);
    since_yes_gives(test, 3500, 2999);
    since_list(4000, event_id, SINCE_A);
    since_yes_gives(test, 5000, 999);
    since_list(6000, event_id, NULL);
    since_yes_gives(test, 7000, 2999);
}

static void since_pictures_that_come_after_the_writing(ctest_t *test, bool has_event) {
    uint8_t event_id[EDITORIAL_ID_BYTES];
    pictures_kit_id(event_id, 1, has_event);
    since_open();
    since_draft(1000, event_id, 1);
    since_list(3000, event_id, SINCE_A);
    since_yes_gives(test, 4000, 2999);
    since_list(5000, event_id, NULL);
    since_yes_gives(test, 6000, 999);
}

static void since_the_fifth_set_takes_the_writing(ctest_t *test, bool has_event) {
    uint8_t event_id[EDITORIAL_ID_BYTES];
    since_start(event_id, has_event);
    since_list(2000, event_id, SINCE_B);
    since_list(3000, event_id, SINCE_C);
    since_list(4000, event_id, SINCE_D);
    since_list(5000, event_id, SINCE_E);
    since_yes_gives(test, 5500, 999);
    since_list(6000, event_id, SINCE_C);
    since_yes_gives(test, 6500, 2999);
    since_list(7000, event_id, SINCE_E);
    since_yes_gives(test, 7500, 999);
    since_list(8000, event_id, SINCE_D);
    since_yes_gives(test, 8500, 3999);
}

static void since_a_new_revision_starts_empty(ctest_t *test, bool has_event) {
    uint8_t event_id[EDITORIAL_ID_BYTES];
    since_start(event_id, has_event);
    since_list(2000, event_id, SINCE_B);
    since_draft(7000, event_id, 2);
    since_yes_gives(test, 7500, 6999);
    since_list(8000, event_id, SINCE_A);
    since_yes_gives(test, 8500, 7999);
}

static void since_another_event_moves_nothing(ctest_t *test, bool has_event) {
    uint8_t event_id[EDITORIAL_ID_BYTES], other[EDITORIAL_ID_BYTES];
    since_start(event_id, has_event);
    pictures_kit_id(other, 2, has_event);
    since_list(3000, other, SINCE_B);
    since_yes(4000);
    CHECK_EQ_I64(test, since_now(), 999);
}

static void t_since_only_a_yes(ctest_t *test) {
    since_only_a_yes_gives_a_moment(test, true);
    since_only_a_yes_gives_a_moment(test, false);
}

static void t_since_unused_picture_after_the_yes(ctest_t *test) {
    since_an_unused_picture_moves_nothing(test, true);
    since_an_unused_picture_moves_nothing(test, false);
}

static void t_since_unused_picture_before_the_yes(ctest_t *test) {
    since_an_unused_picture_before_the_yes(test, true);
    since_an_unused_picture_before_the_yes(test, false);
}

static void t_since_yes_holds(ctest_t *test) {
    since_the_yes_holds_its_moment(test, true);
    since_the_yes_holds_its_moment(test, false);
}

static void t_since_another_event(ctest_t *test) {
    since_another_event_moves_nothing(test, true);
    since_another_event_moves_nothing(test, false);
}

static void t_since_unknown_or_timeless_post(ctest_t *test) {
    uint8_t event_id[EDITORIAL_ID_BYTES];
    pictures_kit_id(event_id, 1, false);
    since_open();
    CHECK_EQ_I64(test, since_now(), 0);
    since_list(500, event_id, SINCE_A);
    since_draft(0, event_id, 1);
    since_list(600, event_id, SINCE_B);
    since_yes(700);
    CHECK_EQ_I64(test, since_now(), 0);
}

static void t_since_a_post_keeps_its_event_among_many(ctest_t *test) {
    uint8_t event_id[EDITORIAL_ID_BYTES], other[EDITORIAL_ID_BYTES];
    since_start(event_id, true);
    for (uint32_t number = 2; number <= POSTING_CONTENT_EVENTS_CAP + 1u; number++) {
        pictures_kit_id(other, number, true);
        since_list(2000 + number, other, NULL);
    }
    since_list(3000, event_id, SINCE_A);
    since_yes(4000);
    CHECK_EQ_I64(test, since_now(), 999);
}

static void t_since_going_back_calendar(ctest_t *test) {
    since_going_back_brings_the_first_moment(test, true);
}

static void t_since_going_back_composed(ctest_t *test) {
    since_going_back_brings_the_first_moment(test, false);
}

static void t_since_every_set_calendar(ctest_t *test) {
    since_every_set_is_remembered(test, true);
}

static void t_since_every_set_composed(ctest_t *test) {
    since_every_set_is_remembered(test, false);
}

static void t_since_no_address_calendar(ctest_t *test) {
    since_no_address_is_a_set(test, true);
}

static void t_since_no_address_composed(ctest_t *test) {
    since_no_address_is_a_set(test, false);
}

static void t_since_pictures_after_the_writing_calendar(ctest_t *test) {
    since_pictures_that_come_after_the_writing(test, true);
}

static void t_since_pictures_after_the_writing_composed(ctest_t *test) {
    since_pictures_that_come_after_the_writing(test, false);
}

static void t_since_fifth_set_calendar(ctest_t *test) {
    since_the_fifth_set_takes_the_writing(test, true);
}

static void t_since_fifth_set_composed(ctest_t *test) {
    since_the_fifth_set_takes_the_writing(test, false);
}

static void t_since_new_revision_calendar(ctest_t *test) {
    since_a_new_revision_starts_empty(test, true);
}

static void t_since_new_revision_composed(ctest_t *test) {
    since_a_new_revision_starts_empty(test, false);
}

CTEST_SUITE("posting_content_since",
            {"only_a_yes", t_since_only_a_yes},
            {"unused_picture_after_the_yes", t_since_unused_picture_after_the_yes},
            {"unused_picture_before_the_yes", t_since_unused_picture_before_the_yes},
            {"yes_holds", t_since_yes_holds},
            {"another_event", t_since_another_event},
            {"going_back_calendar", t_since_going_back_calendar},
            {"going_back_composed", t_since_going_back_composed},
            {"every_set_calendar", t_since_every_set_calendar},
            {"every_set_composed", t_since_every_set_composed},
            {"no_address_calendar", t_since_no_address_calendar},
            {"no_address_composed", t_since_no_address_composed},
            {"pictures_after_the_writing_calendar", t_since_pictures_after_the_writing_calendar},
            {"pictures_after_the_writing_composed", t_since_pictures_after_the_writing_composed},
            {"fifth_set_calendar", t_since_fifth_set_calendar},
            {"fifth_set_composed", t_since_fifth_set_composed},
            {"new_revision_calendar", t_since_new_revision_calendar},
            {"new_revision_composed", t_since_new_revision_composed},
            {"unknown_or_timeless_post", t_since_unknown_or_timeless_post},
            {"kept_among_many_events", t_since_a_post_keeps_its_event_among_many})
