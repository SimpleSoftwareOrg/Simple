#include <stdint.h>
#include <string.h>

#include "apps/club/clubd/press_words/press_words.h"
#include "ctest/ctest.h"
#include "systems/front/system/front_press.h"
#include "systems/posting/editorial/answer_words/answer_words.h"
#include "systems/posting/editorial/approval_words/approval_words.h"
#include "systems/posting/editorial/correct_words/correct_words.h"
#include "systems/posting/editorial/need_words/need_words.h"
#include "systems/posting/editorial/posting_words/posting_words.h"
#include "systems/posting/editorial/posts_checks/posts_checks.h"
#include "systems/posting/editorial/resolve_words/resolve_words.h"
#include "systems/posting/shared/posting_picture_form/posting_picture_form.h"

enum { APPROVE_ROOM = 2048, APPROVE_FORMS = 96 };

static char approve_text[APPROVE_ROOM];
static posting_view_buf approve_buf;
static const char approve_lead[] = "Not approved: ";
static const char approve_default[] = "Not approved. The post itself says why.";
static const char approve_settle[] = "Not approved: this post may already be online. Settle that first.";

static posting_view_buf *approve_start(void) {
    memset(approve_text, 0, sizeof approve_text);
    approve_buf = (posting_view_buf){.data = approve_text, .cap = sizeof approve_text};
    return &approve_buf;
}

static const char *approve_words(core_str_t told) {
    return press_words(FRONT_PRESS_POSTING, FRONT_PRESS_POSTING_APPROVE, PRESS_STATUS_REFUSED, told);
}

static const char *approve_told(ctest_t *test) {
    const char *words = approve_words((core_str_t){approve_text, approve_buf.used});
    CHECK(test, approve_buf.used > 0);
    CHECK(test, strcmp(words, approve_default) != 0);
    CHECK(test, strchr(words, '_') == NULL && strstr(words, "resolve") == NULL && strstr(words, "call ") == NULL);
    return words;
}

static const char *approve_said(ctest_t *test, const char *told) {
    CHECK(test, told != NULL);
    posting_view_buf_cstr(approve_start(), told);
    return approve_told(test);
}

static void t_approve_every_reason_of_the_tool(ctest_t *test) {
    for (uint8_t reason = POSTING_REASON_CALLER_CLASS; reason < POSTING_REASON_END; reason++) {
        (void)approve_said(test, posting_view_reason_text(reason));
    }
    for (uint8_t reason = 1; reason <= EDITORIAL_REJECTED_BAD_RULE; reason++) (void)approve_said(test, posts_reason_text(reason));
    CHECK_EQ_STR(test, approve_said(test, posting_view_reason_text(POSTING_REASON_UNCLEAR)), approve_settle);
}

static void t_approve_of_a_closed_post(ctest_t *test) {
    for (uint8_t state = EDITORIAL_POST_DRAFT; state <= EDITORIAL_POST_WITHDRAWN_STATE; state++) {
        const char *closed = posts_closed_text(POSTING_TOOL_APPROVE, state, EDITORIAL_REJECTED_BAD_TRANSITION);
        const char *stale = posts_stale_text(POSTING_TOOL_APPROVE, state, EDITORIAL_REJECTED_BAD_TRANSITION);
        if (closed != NULL) (void)approve_said(test, closed);
        if (stale != NULL) (void)approve_said(test, stale);
    }
}

static void approve_why(ctest_t *test, const approval_words_case *item) {
    posting_view_buf *buf = approve_start();
    approval_words_put_why(buf, item);
    if (buf->used == 0) return;
    buf = approve_start();
    approval_words_say(buf, item);
    (void)approve_told(test);
}

static void t_approve_every_cause_of_an_approval(ctest_t *test) {
    static posting_content_approval found;
    for (uint8_t why = POSTING_APPROVAL_OK + 1; why < APPROVAL_WORDS_WHYS; why++) {
        approval_words_case item = {.lead = approve_lead, .found = &found, .why = why, .state = EDITORIAL_POST_DRAFT};
        memset(&found, 0, sizeof found);
        approve_why(test, &item);
        item.too_long = 1;
        approve_why(test, &item);
        found.older_live = POSTING_CONTENT_LIVE_LEAVING;
        approve_why(test, &item);
    }
}

static void t_approve_every_form_of_a_picture(ctest_t *test) {
    static posting_content_approval found;
    uint32_t said = 0;
    for (uint8_t form = 1; form < APPROVE_FORMS; form++) {
        approval_words_case item = {.lead = approve_lead, .found = &found, .why = APPROVAL_WORDS_PICTURE_FORM, .form = form};
        if (posting_picture_form_words(form).start == NULL) continue;
        approve_why(test, &item);
        said++;
    }
    CHECK(test, said > 30);
}

static void t_approve_settle_first_is_never_a_plain_no(ctest_t *test) {
    static const uint8_t pub_id[EDITORIAL_ID_BYTES] = {1};
    static posting_content_approval found;
    approval_words_case item = {.lead = approve_lead, .found = &found, .settle_pub = pub_id,
                                .why = POSTING_APPROVAL_UNCLEAR, .state = EDITORIAL_POST_DRAFT};
    approval_words_say(approve_start(), &item);
    CHECK_EQ_STR(test, approve_told(test), approve_settle);
    item.why = POSTING_APPROVAL_NO_NUMBER;
    approval_words_say(approve_start(), &item);
    CHECK_EQ_STR(test, approve_told(test), approve_settle);
    resolve_words_blocked(approve_start(), approve_lead, pub_id);
    CHECK_EQ_STR(test, approve_told(test), approve_settle);
}

static void t_approve_left_to_a_person(ctest_t *test) {
    for (uint8_t hold = PUB_FOLLOW_HOLD_TYPED; hold <= PUB_FOLLOW_HOLD_POSTED; hold++) {
        posting_view_buf *buf = approve_start();
        posting_view_buf_cstr(buf, approve_lead);
        approval_words_put_left(buf, (pub_follow_hold)hold);
        (void)approve_told(test);
    }
}

static void t_approve_a_correction_that_is_lost(ctest_t *test) {
    static const core_str_t number = {"17", 2};
    correct_words_case item = {.message = CORRECT_WORDS_GONE};
    correct_words_why_not(approve_start(), &item);
    (void)approve_told(test);
    item.typed = number;
    correct_words_why_not(approve_start(), &item);
    (void)approve_told(test);
    resolve_words_typed_number_begun(approve_start(), number);
    (void)approve_told(test);
    resolve_words_typed_number_left(approve_start(), number);
    (void)approve_told(test);
}

static void t_approve_the_sheet_and_the_text(ctest_t *test) {
    static const posting_when_moment day = {.year = 2027, .month = 1, .day = 2, .is_local = 1};
    static const posting_lines_moved moved = {0};
    const need_words_post post = {.state = EDITORIAL_POST_DRAFT, .pictures = 1, .pictures_least = 2};
    const posting_when_place place = {0};
    approval_words_refuse_day(approve_start(), &day, &day);
    (void)approve_told(test);
    approval_words_other_day(approve_start(), &day, &day);
    (void)approve_told(test);
    approval_words_refuse_place(approve_start(), &moved, (core_str_t){"Telegram", 8});
    (void)approve_told(test);
    need_words_refuse_pictures(approve_start(), &post, &place);
    (void)approve_told(test);
    answer_words_put_quoted(approve_start(), POSTING_REASON_RESTRICTED_TERM, (core_str_t){"word", 4});
    (void)approve_told(test);
    posting_view_buf_cstr(approve_start(), "Refused: ");
    answer_words_desk(&approve_buf, 2, (core_str_t){"title", 5});
    (void)approve_told(test);
}

static void t_approve_outside_the_table(ctest_t *test) {
    CHECK_EQ_STR(test, approve_words(core_str_from_cstr("Something new.")), approve_default);
    CHECK_EQ_STR(test, approve_words(core_str_from_cstr("")), approve_default);
    CHECK_EQ_STR(test, approve_words((core_str_t){NULL, 0}), approve_default);
    CHECK(test, test != NULL);
}

CTEST_SUITE("press_words_approve",
            {"every_reason_of_the_tool_has_words", t_approve_every_reason_of_the_tool},
            {"a_closed_post_has_words", t_approve_of_a_closed_post},
            {"every_cause_of_an_approval_has_words", t_approve_every_cause_of_an_approval},
            {"every_form_of_a_picture_has_words", t_approve_every_form_of_a_picture},
            {"settle_first_is_never_a_plain_no", t_approve_settle_first_is_never_a_plain_no},
            {"left_to_a_person_has_words", t_approve_left_to_a_person},
            {"a_lost_correction_has_words", t_approve_a_correction_that_is_lost},
            {"the_sheet_and_the_text_have_words", t_approve_the_sheet_and_the_text},
            {"a_text_outside_the_table_gets_the_plain_sentence", t_approve_outside_the_table})
