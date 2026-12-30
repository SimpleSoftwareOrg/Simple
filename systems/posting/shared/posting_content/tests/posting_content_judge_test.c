#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/foreign/posting_foreign.h"
#include "systems/posting/shared/posting_content/tests/posting_content_kit.h"

enum { JUDGE_START = 1800007200, JUDGE_CHANNEL = 2, JUDGE_EVENT = 200, JUDGE_CROWD = 1000 };

typedef struct judge_row {
    int64_t start_utc;
    uint8_t status;
    uint8_t why;
    uint8_t reserved[6];
} judge_row;

static posting_content_state judge_state;
static posting_content_approval judge_found;
static posting_content_view judge_view;
static const uint8_t judge_pub[EDITORIAL_ID_BYTES] = {5};

static void judge_fold(uint16_t kind, const void *payload, uint32_t len) {
    const ev_selector *selector = &posting_content_module.selectors[0];
    ev_head head = {.len = len, .kind = kind, .seq = 1, .time_us = 1800000000000000LL};
    for (uint16_t index = 0; index < selector->fold_count; index++) {
        if (selector->folds[index].kind == kind) selector->folds[index].fold(&judge_state, &head, payload);
    }
}

static void judge_id(uint32_t number, uint8_t out[CALENDAR_ID_BYTES]) {
    memset(out, 0, CALENDAR_ID_BYTES);
    out[0] = (uint8_t)(number & UINT8_MAX);
    out[1] = (uint8_t)((number >> 8) & UINT8_MAX);
}

static void judge_event(uint32_t number, int64_t start_utc, uint8_t status) {
    uint8_t event_id[CALENDAR_ID_BYTES];
    judge_id(number, event_id);
    calendar_event_set event = posting_content_kit_event_fact(event_id, start_utc);
    event.status = status;
    judge_fold(POSTING_FOREIGN_CALENDAR_EVENT_SET, &event, sizeof event);
}

static void judge_remove(uint32_t number) {
    calendar_drop_event event;
    judge_id(number, event.event_id);
    judge_fold(POSTING_FOREIGN_CALENDAR_EVENT_REMOVED, &event, sizeof event);
}

static bool judge_draft(uint32_t number) {
    editorial_post_drafted fact = {.event_start_utc = JUDGE_START, .revision = 1,
                                   .text_bytes = 4, .channel = JUDGE_CHANNEL, .brand = 1, .lang = {'e', 'n'}};
    judge_id(number, fact.post_id);
    judge_id(number, fact.event_id);
    return posting_content_kit_post(&judge_state, &fact, "Text");
}

static bool judge_look(uint32_t number) {
    uint8_t post_id[EDITORIAL_ID_BYTES];
    judge_id(number, post_id);
    return posting_content_approval_of(&judge_state, post_id, &judge_found);
}

static void judge_approved(ctest_t *test) {
    const uint8_t post_id[EDITORIAL_ID_BYTES] = {JUDGE_EVENT};
    editorial_pub_due due = {.pub_id = {5}, .post_id = {JUDGE_EVENT}, .revision = 1, .channel = JUDGE_CHANNEL, .mode = 1};
    memset(&judge_state, 0, sizeof judge_state);
    judge_event(JUDGE_EVENT, JUDGE_START, 1);
    CHECK(test, judge_draft(JUDGE_EVENT));
    CHECK(test, posting_content_kit_approve(&judge_state, post_id));
    judge_fold(EDITORIAL_PUB_DUE, &due, sizeof due);
}

static bool judge_may_go(void) {
    return posting_content_lookup(&judge_state, judge_pub, &judge_view) && judge_view.approved != 0;
}

static void t_the_judge_alone_sees_what_happened_to_the_event(ctest_t *test) {
    static const judge_row rows[5] = {{.start_utc = JUDGE_START, .status = 1, .why = 0},
                                      {.start_utc = JUDGE_START + 3600, .status = 1, .why = 7},
                                      {.start_utc = JUDGE_START - 60, .status = 1, .why = 7},
                                      {.start_utc = JUDGE_START, .status = 3, .why = 4},
                                      {.start_utc = JUDGE_START, .status = 0, .why = 5}};
    for (uint32_t index = 0; index < 5; index++) {
        judge_approved(test);
        CHECK(test, judge_may_go());
        judge_event(JUDGE_EVENT, rows[index].start_utc, rows[index].status);
        CHECK(test, judge_look(JUDGE_EVENT));
        CHECK_EQ_U64(test, judge_found.event_why, rows[index].why);
        CHECK_EQ_U64(test, judge_found.send_why, rows[index].why);
        CHECK(test, judge_may_go() == (rows[index].why == 0));
        judge_event(JUDGE_EVENT, JUDGE_START, 1);
        CHECK(test, judge_may_go());
    }
}

static void t_a_draft_of_a_moved_event_is_judged_before_the_approval(ctest_t *test) {
    memset(&judge_state, 0, sizeof judge_state);
    judge_event(JUDGE_EVENT, JUDGE_START, 1);
    CHECK(test, judge_draft(JUDGE_EVENT));
    judge_event(JUDGE_EVENT, JUDGE_START + 3600, 1);
    CHECK(test, judge_look(JUDGE_EVENT));
    CHECK_EQ_U64(test, judge_found.event_why, POSTING_APPROVAL_EVENT_MOVED);
}

static void t_a_removed_event_is_no_longer_in_the_calendar(ctest_t *test) {
    judge_approved(test);
    judge_remove(JUDGE_EVENT);
    CHECK(test, judge_look(JUDGE_EVENT));
    CHECK_EQ_U64(test, judge_found.event_why, POSTING_APPROVAL_EVENT_GONE);
    CHECK_EQ_U64(test, judge_found.send_why, POSTING_APPROVAL_EVENT_GONE);
    CHECK(test, !judge_may_go());
}

static void t_an_event_never_heard_of_is_unknown(ctest_t *test) {
    memset(&judge_state, 0, sizeof judge_state);
    CHECK(test, judge_draft(JUDGE_EVENT));
    CHECK(test, judge_look(JUDGE_EVENT));
    CHECK_EQ_U64(test, judge_found.event_why, POSTING_APPROVAL_EVENT_UNKNOWN);
}

static void t_an_event_without_room_is_in_the_calendar(ctest_t *test) {
    memset(&judge_state, 0, sizeof judge_state);
    for (uint32_t number = JUDGE_CROWD; number < JUDGE_CROWD + POSTING_EVENT_BOOK_ROWS; number++) {
        judge_event(number, JUDGE_START, 1);
        CHECK(test, judge_draft(number));
    }
    judge_event(JUDGE_EVENT, JUDGE_START, 1);
    CHECK(test, judge_draft(JUDGE_EVENT));
    CHECK(test, judge_look(JUDGE_EVENT));
    CHECK_EQ_U64(test, judge_found.event_why, POSTING_APPROVAL_EVENT_NO_ROOM);
    judge_remove(JUDGE_CROWD);
    CHECK(test, judge_look(JUDGE_EVENT));
    CHECK_EQ_U64(test, judge_found.event_why, POSTING_APPROVAL_EVENT_NO_ROOM);
    judge_event(JUDGE_EVENT, JUDGE_START, 1);
    CHECK(test, judge_look(JUDGE_EVENT));
    CHECK_EQ_U64(test, judge_found.event_why, POSTING_APPROVAL_OK);
}

static void t_a_post_without_a_text_is_not_sent_even_if_it_was_approved(ctest_t *test) {
    static const char *const texts[] = {"", "  \n ", "\xE2\x80\x8B\xEF\xBB\xBF"};
    const uint8_t post_id[EDITORIAL_ID_BYTES] = {JUDGE_EVENT};
    editorial_pub_due due = {.pub_id = {5}, .post_id = {JUDGE_EVENT}, .revision = 1, .channel = JUDGE_CHANNEL, .mode = 1};
    for (uint32_t index = 0; index < 3; index++) {
        editorial_post_drafted fact = {.post_id = {JUDGE_EVENT}, .event_id = {JUDGE_EVENT}, .event_start_utc = JUDGE_START,
                                       .revision = 1, .text_bytes = (uint16_t)strlen(texts[index]), .channel = JUDGE_CHANNEL,
                                       .brand = 1, .lang = {'e', 'n'}};
        memset(&judge_state, 0, sizeof judge_state);
        judge_event(JUDGE_EVENT, JUDGE_START, 1);
        CHECK(test, posting_content_kit_post(&judge_state, &fact, texts[index]));
        CHECK(test, posting_content_kit_approve(&judge_state, post_id));
        judge_fold(EDITORIAL_PUB_DUE, &due, sizeof due);
        CHECK(test, judge_look(JUDGE_EVENT));
        CHECK_EQ_U64(test, judge_found.route_why, POSTING_APPROVAL_NO_TEXT);
        CHECK_EQ_U64(test, judge_found.send_why, POSTING_APPROVAL_NO_TEXT);
        CHECK_EQ_U64(test, judge_found.edit_why, POSTING_APPROVAL_NO_TEXT);
        CHECK(test, !judge_may_go());
        CHECK(test, judge_view.approved_edit == 0);
    }
}

static void t_a_missing_text_is_named_before_an_older_message_that_came(ctest_t *test) {
    static const struct { const char *text; uint8_t why; } CASES[] = {{"Text", POSTING_APPROVAL_OLD_CAME}, {"", POSTING_APPROVAL_NO_TEXT}};
    const uint8_t post_id[EDITORIAL_ID_BYTES] = {JUDGE_EVENT};
    static const editorial_pub_due due = {.pub_id = {5}, .post_id = {JUDGE_EVENT}, .revision = 1, .channel = JUDGE_CHANNEL, .mode = 1};
    static const editorial_pub_live live = {.pub_id = {5}};
    for (uint32_t index = 0; index < 2; index++) {
        editorial_post_drafted fact = {.post_id = {JUDGE_EVENT}, .event_id = {JUDGE_EVENT}, .event_start_utc = JUDGE_START,
                                       .revision = 2, .text_bytes = (uint16_t)strlen(CASES[index].text), .channel = JUDGE_CHANNEL,
                                       .brand = 1, .lang = {'e', 'n'}};
        memset(&judge_state, 0, sizeof judge_state);
        judge_state.channels[JUDGE_CHANNEL - 1] = (posting_content_channel){.has_desc = 1, .desc = {.service = 1, .flags = EDITORIAL_CHAN_CAN_EDIT}};
        judge_event(JUDGE_EVENT, JUDGE_START, 1);
        CHECK(test, posting_content_kit_post(&judge_state, &fact, CASES[index].text));
        CHECK(test, posting_content_kit_approve(&judge_state, post_id));
        judge_fold(EDITORIAL_PUB_DUE, &due, sizeof due);
        judge_fold(EDITORIAL_PUB_LIVE, &live, sizeof live);
        CHECK(test, judge_look(JUDGE_EVENT));
        CHECK_EQ_U64(test, judge_found.send_why, CASES[index].why);
    }
}

CTEST_SUITE("posting_content_judge",
            {"a_missing_text_is_named_before_an_older_message_that_came", t_a_missing_text_is_named_before_an_older_message_that_came},
            {"the_judge_alone_sees_what_happened_to_the_event", t_the_judge_alone_sees_what_happened_to_the_event},
            {"a_draft_of_a_moved_event_is_judged_before_the_approval", t_a_draft_of_a_moved_event_is_judged_before_the_approval},
            {"a_removed_event_is_no_longer_in_the_calendar", t_a_removed_event_is_no_longer_in_the_calendar},
            {"an_event_never_heard_of_is_unknown", t_an_event_never_heard_of_is_unknown},
            {"an_event_without_room_is_in_the_calendar", t_an_event_without_room_is_in_the_calendar},
            {"a_post_without_a_text_is_not_sent_even_if_it_was_approved", t_a_post_without_a_text_is_not_sent_even_if_it_was_approved})
