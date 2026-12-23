#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/editorial/correct_words/correct_words.h"

enum { CASE_START = 1800000000, CASE_AHEAD = CASE_START - 60, CASE_BEGUN = CASE_START + 60, CASE_OVER = CASE_START + 200000, CASE_CHANNEL = 1 };

typedef struct case_row {
    const char *number;
    int64_t now_utc;
    uint8_t state;
    bool is_open;
    uint8_t reserved[6];
    const char *says;
} case_row;

static posting_content_state case_content;
static char case_room[APPROVAL_WORDS_MAX];
static const uint8_t CASE_POST[EDITORIAL_ID_BYTES] = {7};

static correct_words_case case_of(const case_row *row) {
    correct_words_case item = {.message = CORRECT_WORDS_NO_MESSAGE};
    posting_content_post *post = &case_content.posts[0];
    memset(&case_content, 0, sizeof case_content);
    case_content.times.has_newest = 1;
    case_content.times.newest_us = row->now_utc * 1000000;
    case_content.channels[CASE_CHANNEL - 1].has_desc = 1;
    case_content.channels[CASE_CHANNEL - 1].desc.mode = EDITORIAL_MODE_API;
    case_content.channels[CASE_CHANNEL - 1].desc.flags = EDITORIAL_CHAN_CAN_DELETE;
    post->used = 1;
    memcpy(post->post_id, CASE_POST, sizeof CASE_POST);
    post->event_start_utc = CASE_START;
    post->channel = CASE_CHANNEL;
    item.post = (approval_words_post){.content = &case_content, .post_id = CASE_POST, .channel = CASE_CHANNEL, .state = row->state};
    if (row->number != NULL) item.typed = core_str_from_cstr(row->number);
    return item;
}

static void check_row(ctest_t *test, const case_row *row, const correct_words_case *item) {
    posting_view_buf buf = {.data = case_room, .cap = sizeof case_room - 1u};
    CHECK(test, correct_words_edit_is_open(item) == row->is_open);
    if (row->is_open) return;
    correct_words_why_not(&buf, item);
    case_room[buf.used] = '\0';
    CHECK(test, !buf.overflow);
    CHECK_EQ_STR(test, case_room, row->says);
    if (row->now_utc != CASE_AHEAD) CHECK(test, strstr(case_room, "schedule") == NULL);
}

static void check_online(ctest_t *test, const case_row *row, correct_words_message message) {
    correct_words_case item = case_of(row);
    item.message = message;
    check_row(test, row, &item);
}

static void t_a_live_post_takes_a_new_text_until_the_event_is_over(ctest_t *test) {
    static const int64_t OPEN_AT[] = {CASE_AHEAD, CASE_BEGUN};
    for (size_t index = 0; index < sizeof OPEN_AT / sizeof OPEN_AT[0]; index++) {
        case_row row = {NULL, OPEN_AT[index], EDITORIAL_POST_SCHEDULED_STATE, true, {0}, NULL};
        check_online(test, &row, CORRECT_WORDS_CHANGEABLE);
        row.state = EDITORIAL_POST_DRAFT;
        check_online(test, &row, CORRECT_WORDS_CHANGEABLE);
    }
    check_online(test, &(case_row){NULL, CASE_OVER, EDITORIAL_POST_DRAFT, false, {0},
                                   "Not changed: the event is over, so the text online stays as it is."}, CORRECT_WORDS_CHANGEABLE);
}

static void t_a_channel_that_cannot_change_a_message_says_by_hand_after_the_start(ctest_t *test) {
    static const char BY_HAND[] = "Not changed: this post is live, and Simple cannot change it on this channel. Correct it there by hand. The event has"
                                  " begun, so no new post goes out.";
    check_online(test, &(case_row){NULL, CASE_BEGUN, EDITORIAL_POST_APPROVED_STATE, false, {0}, BY_HAND}, CORRECT_WORDS_FIXED);
    check_online(test, &(case_row){NULL, CASE_BEGUN, EDITORIAL_POST_DRAFT, false, {0}, BY_HAND}, CORRECT_WORDS_FIXED);
    check_online(test, &(case_row){NULL, CASE_AHEAD, EDITORIAL_POST_DRAFT, true, {0}, NULL}, CORRECT_WORDS_FIXED);
}

static void t_a_message_that_is_gone_is_never_sent_anew_after_the_start(ctest_t *test) {
    case_row ahead = {NULL, CASE_AHEAD, EDITORIAL_POST_APPROVED_STATE, false, {0},
                      "Not changed: a later look did not find this post on the channel. Open the channel and look. If the post is"
                      " really gone, call withdraw, then edit, approve and schedule: it goes out as a new post."};
    check_online(test, &ahead, CORRECT_WORDS_GONE);
    ahead.state = EDITORIAL_POST_DRAFT;
    check_online(test, &ahead, CORRECT_WORDS_GONE);
    check_online(test, &(case_row){NULL, CASE_BEGUN, EDITORIAL_POST_DRAFT, false, {0},
                                   "Not changed: a later look did not find this post on the channel, and the event has begun, so no new post goes"
                                   " out. If the post is still there, correct it there by hand."}, CORRECT_WORDS_GONE);
}

static void t_a_typed_number_is_corrected_by_hand(ctest_t *test) {
    const case_row row = {"41", CASE_BEGUN, EDITORIAL_POST_DRAFT, false, {0}, ""};
    correct_words_case item = case_of(&row);
    posting_view_buf buf = {.data = case_room, .cap = sizeof case_room - 1u};
    item.message = CORRECT_WORDS_CHANGEABLE;
    CHECK(test, !correct_words_edit_is_open(&item));
    correct_words_why_not(&buf, &item);
    case_room[buf.used] = '\0';
    CHECK(test, strstr(case_room, "correct it there by hand. The event has begun, so no new post goes out.") != NULL);
    CHECK(test, strstr(case_room, "schedule") == NULL);
}

static void t_a_post_that_is_not_online_keeps_its_rule(ctest_t *test) {
    const case_row draft = {NULL, CASE_OVER, EDITORIAL_POST_DRAFT, true, {0}, NULL};
    const case_row planned = {NULL, CASE_AHEAD, EDITORIAL_POST_SCHEDULED_STATE, false, {0},
                              "Not changed: this post is approved. To change it, call withdraw, then edit, approve and schedule."};
    correct_words_case item = case_of(&draft);
    check_row(test, &draft, &item);
    item = case_of(&planned);
    check_row(test, &planned, &item);
}

CTEST_SUITE("correct_words", {"a_live_post_takes_a_new_text", t_a_live_post_takes_a_new_text_until_the_event_is_over},
            {"by_hand_after_the_start", t_a_channel_that_cannot_change_a_message_says_by_hand_after_the_start},
            {"a_message_that_is_gone", t_a_message_that_is_gone_is_never_sent_anew_after_the_start},
            {"a_typed_number", t_a_typed_number_is_corrected_by_hand},
            {"a_post_that_is_not_online", t_a_post_that_is_not_online_keeps_its_rule})
