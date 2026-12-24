#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/editorial/alert_words/alert_words.h"
#include "systems/posting/editorial/approval_words/approval_words.h"
#include "systems/posting/editorial/live_words/live_words.h"
#include "systems/posting/editorial/resolve_words/resolve_words.h"

enum { HAND_ROOM = 2048, HAND_FLAGS = 256, HAND_STATES = 7 };

typedef struct hand_tally {
    uint32_t said;
    uint32_t sent;
    uint32_t blind;
} hand_tally;

static const uint8_t HAND_PUB[EDITORIAL_ID_BYTES] = {1};
static char hand_room[HAND_ROOM];
static hand_tally hand_seen;

static bool hand_is_a_fact(const char *place) {
    static const char *const FACTS[] = {"typed ", "corrected "};
    for (uint32_t index = 0; index < sizeof FACTS / sizeof FACTS[0]; index++) {
        size_t len = strlen(FACTS[index]);
        if (place >= hand_room + len && memcmp(place - len, FACTS[index], len) == 0) return true;
    }
    return false;
}

static const char *hand_step(void) {
    const char *place = strstr(hand_room, "by hand");
    while (place != NULL && hand_is_a_fact(place)) place = strstr(place + 1, "by hand");
    return place;
}

static posting_view_buf hand_open(void) {
    memset(hand_room, 0, sizeof hand_room);
    return (posting_view_buf){.data = hand_room, .cap = sizeof hand_room - 1u};
}

static void hand_judge(ctest_t *test, const posting_view_buf *buf) {
    const char *step = hand_step();
    const char *look = strstr(hand_room, "ook first whether message 42 is this post");
    CHECK(test, !buf->overflow);
    hand_seen.said += 1u;
    if (step == NULL) return;
    hand_seen.sent += 1u;
    if (look == NULL || look > step || strstr(hand_room, "leave that message alone") == NULL) hand_seen.blind += 1u;
}

static void hand_all_seen(ctest_t *test, uint32_t least) {
    CHECK_EQ_U64(test, hand_seen.blind, 0);
    CHECK(test, hand_seen.sent >= least);
    CHECK(test, hand_seen.said >= hand_seen.sent);
    memset(&hand_seen, 0, sizeof hand_seen);
}

static void hand_live(ctest_t *test, uint8_t reason, uint8_t flags) {
    live_words_case item = {.number = core_str_from_cstr("42"), .reason = reason, .post_state = flags >> 3u, .is_typed = 1};
    posting_view_buf buf = hand_open();
    item.can_edit = flags & 1u;
    item.can_delete = (flags >> 1u) & 1u;
    item.is_kept = (flags >> 2u) & 1u;
    live_words_do(&buf, &item);
    hand_judge(test, &buf);
    buf = hand_open();
    live_words_left_do(&buf, &item);
    hand_judge(test, &buf);
}

static void t_by_hand_every_alert_looks_first(ctest_t *test) {
    for (uint8_t reason = 1; reason <= POSTING_ALERT_REASON_ATTENTION_MAX; reason++) {
        for (uint32_t flags = 0; flags < HAND_STATES * 8u; flags++) hand_live(test, reason, (uint8_t)flags);
    }
    hand_all_seen(test, 1000);
}

static resolve_words_case hand_case(uint32_t flags) {
    resolve_words_case item = {.pub_id = HAND_PUB, .text = core_str_from_cstr("Blue Party"), .number = core_str_from_cstr("42"), .now_utc = 1};
    item.is_edit = flags & 1u;
    item.is_typed = item.is_edit;
    item.is_withdrawn = (flags >> 1u) & 1u;
    item.can_edit = (flags >> 2u) & 1u;
    item.can_delete = (flags >> 3u) & 1u;
    item.is_moved = (flags >> 4u) & 1u;
    item.is_refused = item.is_edit & (flags >> 5u);
    item.next = (uint8_t)((flags >> 6u) % 3u);
    return item;
}

static void t_by_hand_every_answer_of_resolve_looks_first(ctest_t *test) {
    static void (*const SAY[])(posting_view_buf *buf, const resolve_words_case *item) = {resolve_words_ask, resolve_words_online, resolve_words_left};
    for (uint32_t flags = 0; flags < HAND_FLAGS; flags++) {
        const resolve_words_case item = hand_case(flags);
        for (uint32_t index = 0; index < sizeof SAY / sizeof SAY[0]; index++) {
            posting_view_buf buf = hand_open();
            SAY[index](&buf, &item);
            hand_judge(test, &buf);
        }
    }
    hand_all_seen(test, 100);
}

static void hand_two_online(ctest_t *test) {
    posting_view_buf buf = hand_open();
    resolve_words_two_online(&buf, HAND_PUB, core_str_from_cstr("42"));
    hand_judge(test, &buf);
    buf = hand_open();
    resolve_words_stays(&buf, &(resolve_words_old){.pub_id = HAND_PUB, .typed_number = core_str_from_cstr("42")});
    hand_judge(test, &buf);
}

static void t_by_hand_every_refusal_looks_first(ctest_t *test) {
    static void (*const SAY[])(posting_view_buf *buf, core_str_t number) = {resolve_words_typed_number_edit, resolve_words_typed_number_begun,
                                                                            resolve_words_typed_number_left, resolve_words_typed_kept,
                                                                            approval_words_by_hand};
    static const resolve_words_no WHY[] = {RESOLVE_WORDS_NO_TYPED, RESOLVE_WORDS_NO_KNOWN, RESOLVE_WORDS_NO_TAKEN, RESOLVE_WORDS_NO_CLEAR};
    for (uint32_t index = 0; index < sizeof SAY / sizeof SAY[0]; index++) {
        posting_view_buf buf = hand_open();
        SAY[index](&buf, core_str_from_cstr("42"));
        hand_judge(test, &buf);
    }
    hand_two_online(test);
    for (uint32_t index = 0; index < sizeof WHY / sizeof WHY[0]; index++) {
        posting_view_buf buf = hand_open();
        resolve_words_refuse(&buf, WHY[index]);
        hand_judge(test, &buf);
    }
    hand_all_seen(test, sizeof SAY / sizeof SAY[0] + 1u);
}

static void t_by_hand_the_answer_of_withdraw_looks_first(ctest_t *test) {
    const resolve_words_deletion told = {.number = core_str_from_cstr("42"), .is_typed = 1, .gone_pub_id = HAND_PUB};
    posting_view_buf buf = hand_open();
    resolve_words_put_deletion(&buf, &told);
    hand_judge(test, &buf);
    hand_all_seen(test, 1);
}

static void hand_draft(ctest_t *test, uint8_t state, uint8_t can_edit) {
    static posting_content_approval found;
    approval_words_case item = {.found = &found, .typed_number = core_str_from_cstr("42"), .state = state, .online = 1};
    posting_view_buf buf = hand_open();
    found.can_edit = can_edit;
    approval_words_online(&buf, &item);
    hand_judge(test, &buf);
}

static void t_by_hand_a_draft_beside_a_live_message_looks_first(ctest_t *test) {
    for (uint8_t state = EDITORIAL_POST_DRAFT; state <= EDITORIAL_POST_WITHDRAWN_STATE; state++) {
        hand_draft(test, state, 0);
        hand_draft(test, state, 1);
    }
    hand_all_seen(test, 8);
}

static void t_by_hand_a_number_that_is_missing_still_reads_well(ctest_t *test) {
    posting_view_buf buf = hand_open();
    posting_view_put_look_first(&buf, (core_str_t){NULL, 0}, POSTING_LINES_LOOK_SENTENCE);
    CHECK_EQ_STR(test, hand_room, "Look first whether the message with that number is this post; if it is not, leave that message alone and"
                                  " find this post on the channel. Then ");
}

CTEST_SUITE("by_hand_words",
            {"every_alert_looks_first", t_by_hand_every_alert_looks_first},
            {"every_answer_of_resolve_looks_first", t_by_hand_every_answer_of_resolve_looks_first},
            {"every_refusal_looks_first", t_by_hand_every_refusal_looks_first},
            {"the_answer_of_withdraw_looks_first", t_by_hand_the_answer_of_withdraw_looks_first},
            {"a_draft_beside_a_live_message_looks_first", t_by_hand_a_draft_beside_a_live_message_looks_first},
            {"a_number_that_is_missing_still_reads_well", t_by_hand_a_number_that_is_missing_still_reads_well})
