#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/foreign/posting_foreign.h"
#include "systems/posting/shared/posting_content/posting_content.h"
#include "systems/posting/shared/posting_pictures/tests/posting_pictures_kit.h"

static posting_content_state since_state;
static uint64_t since_seq;
static uint8_t since_post[EDITORIAL_ID_BYTES];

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
    since_fold(EDITORIAL_POST_DRAFTED, at_s, room, sizeof room);
}

static void since_list(int64_t at_s, const uint8_t event_id[EDITORIAL_ID_BYTES], const char *address) {
    static pictures_kit_list list;
    uint16_t kind = posting_approval_has_no_event(event_id) ? EDITORIAL_POST_IMAGES_SET
                                                            : POSTING_FOREIGN_CALENDAR_EVENT_IMAGES_SET;
    pictures_kit_start(&list, event_id);
    if (address != NULL) pictures_kit_add(&list, "square", address);
    since_fold(kind, at_s, list.bytes, list.len);
}

static void since_check_both_orders(ctest_t *test, bool has_event) {
    uint8_t event_id[EDITORIAL_ID_BYTES];
    pictures_kit_id(event_id, 1, has_event);
    since_open();
    since_draft(1000, event_id, 1);
    CHECK_EQ_I64(test, posting_content_since(&since_state, since_post), 999);
    since_list(2000, event_id, "https://store.example/a.jpg");
    CHECK_EQ_I64(test, posting_content_since(&since_state, since_post), 1999);
    since_draft(3000, event_id, 2);
    CHECK_EQ_I64(test, posting_content_since(&since_state, since_post), 2999);
    since_list(4000, event_id, "https://store.example/a.jpg");
    CHECK_EQ_I64(test, posting_content_since(&since_state, since_post), 2999);
    since_list(5000, event_id, "https://store.example/b.jpg");
    CHECK_EQ_I64(test, posting_content_since(&since_state, since_post), 4999);
}

static void t_since_composed_post(ctest_t *test) {
    since_check_both_orders(test, false);
}

static void t_since_calendar_post(ctest_t *test) {
    since_check_both_orders(test, true);
}

static void t_since_unknown_or_timeless_post(ctest_t *test) {
    uint8_t event_id[EDITORIAL_ID_BYTES];
    pictures_kit_id(event_id, 1, false);
    since_open();
    CHECK_EQ_I64(test, posting_content_since(&since_state, since_post), 0);
    since_list(500, event_id, "https://store.example/a.jpg");
    since_draft(0, event_id, 1);
    CHECK_EQ_I64(test, posting_content_since(&since_state, since_post), 0);
}

static void t_since_time_leaves_with_the_slot(ctest_t *test) {
    uint8_t event_id[EDITORIAL_ID_BYTES];
    uint32_t left = 0;
    since_open();
    pictures_kit_id(event_id, 1, true);
    since_list(2000, event_id, "https://store.example/a.jpg");
    for (uint32_t number = 2; number <= POSTING_CONTENT_EVENTS_CAP + 1u; number++) {
        pictures_kit_id(event_id, number, true);
        since_list(2000 + number, event_id, NULL);
    }
    for (uint32_t slot = 0; slot < POSTING_CONTENT_EVENTS_CAP; slot++) {
        if (since_state.event_listed_utc[slot] != 0) left++;
    }
    CHECK_EQ_U64(test, left, 0);
}

CTEST_SUITE("posting_content_since",
            {"composed_post", t_since_composed_post},
            {"calendar_post", t_since_calendar_post},
            {"unknown_or_timeless_post", t_since_unknown_or_timeless_post},
            {"time_leaves_with_the_slot", t_since_time_leaves_with_the_slot})
