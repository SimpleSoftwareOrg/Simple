#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/editorial/answer_words/answer_words.h"
#include "systems/posting/editorial/posting_words/posting_words.h"

static const char WORDS_LINES[] =
    "05000000000000000000000000000000 1 0\n"
    "06000000000000000000000000000000 0 50 2 title\n"
    "07000000000000000000000000000000 1 0\n";
static char words_room[1024];
static uint8_t words_ids[POSTING_APPROVE_PERIOD_MAX][EDITORIAL_ID_BYTES];

static posting_view_buf words_open(void) {
    memset(words_room, 0, sizeof words_room);
    return (posting_view_buf){.data = words_room, .cap = sizeof words_room - 1u};
}

static const char *words_line(const char *line) {
    unsigned char bytes[128] = {0};
    size_t len = strlen(line);
    posting_view_buf buf = words_open();
    if (len > sizeof bytes) return "the line is too long for this test";
    memcpy(bytes, line, len);
    answer_words_period_line(&buf, bytes, len);
    return words_room;
}

static const char *words_line_of(const char *line) {
    char bare[128];
    (void)snprintf(bare, sizeof bare, "%.*s", (int)strcspn(line, "\n"), line);
    return words_line(bare);
}

static void t_answer_words_find_the_approved_lines(ctest_t *test) {
    unsigned char bytes[sizeof WORDS_LINES];
    memcpy(bytes, WORDS_LINES, sizeof bytes);
    CHECK_EQ_U64(test, answer_words_approved((ev_bytes){.bytes = bytes, .len = sizeof bytes - 1u}, words_ids[0]), 2u);
    CHECK_EQ_U64(test, words_ids[0][0], 5u);
    CHECK_EQ_U64(test, words_ids[1][0], 7u);
    CHECK_EQ_U64(test, answer_words_approved((ev_bytes){0}, words_ids[0]), 0u);
}

static void t_answer_words_of_a_period_line(ctest_t *test) {
    CHECK_EQ_STR(test, words_line("05000000000000000000000000000000 1 0"), "05000000000000000000000000000000 approved");
    CHECK_EQ_STR(test, words_line("06000000000000000000000000000000 0 50 2 title"),
                 "06000000000000000000000000000000 refused: desk cannot type this post (2 characters, first field title).\n");
    CHECK_EQ_STR(test, words_line("06000000000000000000000000000000 0 6"),
                 "06000000000000000000000000000000 refused: it is not a draft any more: it was approved, withdrawn or rejected, or it is"
                 " stale; call show to see which\n");
    CHECK_EQ_STR(test, words_line("06000000000000000000000000000000 0 53 1 2"),
                 "06000000000000000000000000000000 refused: the post has 1 picture, but its channel needs at least 2.\n");
    CHECK_EQ_STR(test, words_line("too short"), "");
}

static const char *words_item(uint16_t start, const answer_words_item *item, uint16_t *used) {
    static char tail[EDITORIAL_POSTING_TAIL_MAX];
    memset(tail, 0, sizeof tail);
    *used = start;
    answer_words_put_item(tail, used, item);
    tail[sizeof tail - 1u] = '\0';
    return tail + start;
}

static void t_answer_words_put_what_the_line_reader_reads(ctest_t *test) {
    static const uint8_t POST[EDITORIAL_ID_BYTES] = {6};
    answer_words_item item = {.post_id = POST};
    uint16_t used = 0;
    CHECK_EQ_STR(test, words_item(0, &item, &used), "06000000000000000000000000000000 1 0\n");
    CHECK_EQ_U64(test, used, 37);
    item = (answer_words_item){.post_id = POST, .is_moved = 1u, .shown_day = 20834};
    CHECK_EQ_STR(test, words_item(0, &item, &used) + 32, " 1 0 20834\n");
    item.shown_day = 0;
    CHECK_EQ_STR(test, words_item(0, &item, &used) + 32, " 1 0 0\n");
    item = (answer_words_item){.post_id = POST, .reason = POSTING_REASON_DESK_UNTYPEABLE, .count = 1200u, .field = "title"};
    CHECK_EQ_STR(test, words_item(0, &item, &used), "06000000000000000000000000000000 0 50 1200 title\n");
    item = (answer_words_item){.post_id = POST, .reason = POSTING_REASON_TOO_FEW_PICTURES, .count = 0u, .least = 1u};
    CHECK_EQ_STR(test, words_item(0, &item, &used) + 32, " 0 53 0 1\n");
    item = (answer_words_item){.post_id = POST, .reason = 7u};
    CHECK_EQ_STR(test, words_item(0, &item, &used) + 32, " 0 7\n");
    CHECK_EQ_STR(test, words_item(EDITORIAL_POSTING_TAIL_MAX - 63u, &item, &used), "");
    CHECK_EQ_U64(test, used, EDITORIAL_POSTING_TAIL_MAX - 63u);
}

static void t_answer_words_write_and_read_every_reason(ctest_t *test) {
    static const uint8_t POST[EDITORIAL_ID_BYTES] = {6};
    static char wanted[256];
    uint16_t used = 0;
    for (uint32_t reason = 1u; reason <= POSTING_REASON_READ_MAX; reason++) {
        answer_words_item item = {.post_id = POST, .reason = (uint8_t)reason};
        const char *line = words_item(0, &item, &used);
        (void)snprintf(wanted, sizeof wanted, "06000000000000000000000000000000 0 %u\n", (unsigned)reason);
        CHECK_EQ_STR(test, line, wanted);
        if (reason == POSTING_REASON_BAD_TRANSITION) continue;
        (void)snprintf(wanted, sizeof wanted, "06000000000000000000000000000000 refused: Refused: unknown reason %u.\n", (unsigned)reason);
        if (posting_view_reason_known((uint8_t)reason)) {
            (void)snprintf(wanted, sizeof wanted, "06000000000000000000000000000000 refused: %s\n", posting_view_reason_text((uint8_t)reason));
        }
        CHECK_EQ_STR(test, words_line_of(line), wanted);
    }
}

static void t_answer_words_never_leave_a_reason_empty(ctest_t *test) {
    static const char *const LINES[][2] = {
        {" 0 63", " refused: Refused: unknown reason 63.\n"},   {" 0 128", " refused: Refused: unknown reason 128.\n"},
        {" 0 255", " refused: Refused: unknown reason 255.\n"}, {" 0 256", " refused: Refused: unknown reason.\n"},
        {" 0 0", " refused: Refused: unknown reason.\n"},       {" 0 ", " refused: Refused: unknown reason.\n"},
        {" 0 x", " refused: Refused: unknown reason.\n"},       {" 0 99999999999", " refused: Refused: unknown reason.\n"}};
    char line[64];
    for (size_t row = 0; row < sizeof LINES / sizeof LINES[0]; row++) {
        (void)snprintf(line, sizeof line, "06000000000000000000000000000000%s", LINES[row][0]);
        CHECK_EQ_STR(test, words_line(line) + 32, LINES[row][1]);
    }
}

static void t_answer_words_of_a_single_answer(ctest_t *test) {
    editorial_posting_answered answer = {.post_id = {5}, .revision = 3, .count = 2, .action = POSTING_TOOL_REJECT,
                                         .period_from_utc = 1800007200};
    posting_view_buf buf = words_open();
    answer_words_decided(&buf, &answer);
    CHECK_EQ_STR(test, words_room, "Rejected post 05000000000000000000000000000000 revision=3");
    buf = words_open();
    answer_words_scheduled(&buf, &answer);
    CHECK_EQ_STR(test, words_room, "Scheduled post 05000000000000000000000000000000 revision=3 ch=2 due_utc=1800007200\n");
    buf = words_open();
    answer_words_cleared(&buf, &answer);
    CHECK_EQ_STR(test, words_room, "Cleared stop site_id=3 reason=2\n");
    buf = words_open();
    answer_words_edited(&buf, &answer, (ev_bytes){0}, ANSWER_WORDS_APPROVE_TAKES);
    CHECK_EQ_STR(test, words_room, "Edited post 05000000000000000000000000000000 revision=3\n"
                                   "Nothing goes out before it is approved: call show, then approve.\n");
}

static void t_answer_words_of_an_edit_during_a_call(ctest_t *test) {
    editorial_posting_answered answer = {.post_id = {5}, .revision = 3};
    posting_view_buf buf = words_open();
    answer_words_edited(&buf, &answer, (ev_bytes){0}, ANSWER_WORDS_APPROVE_BEING_SENT);
    CHECK_EQ_STR(test, words_room, "Edited post 05000000000000000000000000000000 revision=3\n"
                                   "Nothing of this new text goes out before it is approved. The post is being sent right now with its older text,"
                                   " and the channel has not answered yet. Wait a minute, then call waiting: it names the next step.\n");
    buf = words_open();
    answer_words_edited(&buf, &answer, (ev_bytes){0}, ANSWER_WORDS_APPROVE_NOT_ASKED);
    CHECK_EQ_STR(test, words_room, "Edited post 05000000000000000000000000000000 revision=3\n"
                                   "Nothing goes out before it is approved: look at it with show.\n");
    buf = words_open();
    answer_words_edited(&buf, &answer, (ev_bytes){0}, ANSWER_WORDS_APPROVE_REFUSES);
    CHECK_EQ_STR(test, words_room, "Edited post 05000000000000000000000000000000 revision=3\n"
                                   "Nothing goes out before it is approved: look at it with show; `approve` refuses this post now, and show says why.\n");
}

static void t_answer_words_of_a_shown_post(ctest_t *test) {
    char names[2][EDITORIAL_IMAGE_NAME_BYTES] = {"one", "two"};
    posting_view_buf buf = words_open();
    answer_words_images(&buf, names[0], 2);
    answer_words_images(&buf, names[0], 0);
    answer_words_cuts(&buf, 0);
    answer_words_cuts(&buf, 1u | (1u << 7u) | (1u << 8u));
    answer_words_text(&buf, core_str_from_cstr("a\tb\nc"), 5u);
    CHECK_EQ_STR(test, words_room, "images: one,two\nimages: none\ncut: none\n"
                 "cut: djs (over byte bound), tickets (over item or name bound), images (over limit or invalid url/variant)\n"
                 "text:\na b\nc");
}

static void t_answer_words_why_there_is_no_draft(ctest_t *test) {
    const char lang[EDITORIAL_LANG_BYTES] = {'e', 'n'};
    posting_view_buf buf = words_open();
    answer_words_no_draft(&buf, 2, lang, DRAFT_FORM_NO_TIME);
    CHECK_EQ_STR(test, words_room, "ch=2 lang=en post=none, no draft: the venue's time zone is not set\n");
    buf = words_open();
    buf.cap = 20u;
    answer_words_no_draft(&buf, 2, lang, DRAFT_FORM_TOO_LONG);
    CHECK_EQ_U64(test, buf.used, 0u);
}

static void t_answer_words_say_why_a_text_was_kept(ctest_t *test) {
    const answer_words_choice choice = {.places = 0};
    posting_view_buf buf = words_open();
    answer_words_kept(&buf);
    answer_words_cause(&buf, EDITORIAL_STALE_RULE_CHANGED);
    CHECK_EQ_STR(test, words_room, "kept: a person wrote this text, so it was not replaced. Changed since: the channel's form or the time zone");
    buf = words_open();
    answer_words_cause(&buf, EDITORIAL_STALE_EVENT_CHANGED);
    CHECK_EQ_STR(test, words_room, "the event, a picture or a setting");
    buf = words_open();
    answer_words_cause(&buf, EDITORIAL_STALE_PERSON_EDITS);
    CHECK_EQ_STR(test, words_room, "a person writes a new text");
    buf = words_open();
    answer_words_choose(&buf, &choice);
    CHECK_EQ_STR(test, words_room, "choose: ask the person for one text, call edit with it, then approve. new_text is written by Simple;"
                                   " text is theirs, unchanged.\n");
}

static void t_answer_words_offer_the_new_time_first(ctest_t *test) {
    const answer_words_choice one = {.places = 1u, .is_moved = 1u};
    const answer_words_choice none = {.is_moved = 1u, .is_new_day = 1u};
    posting_view_buf buf = words_open();
    answer_words_choose(&buf, &one);
    CHECK(test, strstr(words_room, "then approve. edited_text_new_time is their text with the new time (changed in 1 place); new_text is") != NULL);
    CHECK(test, strstr(words_room, "check: ") == NULL);
    buf = words_open();
    answer_words_choose(&buf, &none);
    CHECK(test, strstr(words_room, "check: the edited text does not name the old start in numbers.\n") != NULL);
    CHECK(test, strstr(words_room, "check: the day changed; look for weekdays") != NULL);
    buf = words_open();
    answer_words_new_time(&buf, core_str_from_cstr("At 22:00"), 10u);
    CHECK_EQ_STR(test, words_room, "edited_text_new_time (without the \"| \" before each line):\n| At 22:00\n");
}

static void t_answer_words_name_the_changed_facts(ctest_t *test) {
    posting_view_buf buf = words_open();
    answer_words_facts(&buf, 0u, true);
    CHECK_EQ_U64(test, buf.used, 0u);
    answer_words_facts(&buf, DRAFT_EVENT_CHANGED_NAME | DRAFT_EVENT_CHANGED_PRICES, false);
    CHECK_EQ_STR(test, words_room, "; the title; the tickets");
    buf = words_open();
    answer_words_facts(&buf, UINT8_MAX, true);
    CHECK_EQ_STR(test, words_room, "the start or the end; the title; the page name; the texts; the tickets; the pictures");
}

static void t_answer_words_mark_every_line_of_a_new_text(ctest_t *test) {
    posting_view_buf buf = words_open();
    answer_words_new_text(&buf, core_str_from_cstr("one\ntext:"), 10u);
    CHECK_EQ_STR(test, words_room, "new_text (without the \"| \" before each line):\n| one\n| text:\n");
    buf = words_open();
    answer_words_no_new_text(&buf, DRAFT_FORM_NO_TIME);
    CHECK_EQ_STR(test, words_room, "new_text: none, the venue's time zone is not set\n");
}

static void t_answer_words_leave_room_for_the_text_of_the_person(ctest_t *test) {
    posting_view_buf buf = words_open();
    answer_words_new_text(&buf, core_str_from_cstr("one"), sizeof words_room - 40u);
    CHECK_EQ_U64(test, buf.used, strlen("new_text: too long to show beside this one.\n"));
    CHECK_EQ_MEM(test, words_room, buf.used, "new_text: too long to show beside this one.\n", buf.used);
    CHECK(test, !buf.overflow && buf.cap == sizeof words_room - 1u);
}

static void t_answer_words_text_refusal_quotes_and_escapes(ctest_t *test) {
    answer_words_refusal term = {.text = core_str_from_cstr("two free\ndrinks"), .match_offset = 4u, .match_len = 11u,
                                 .reason = POSTING_REASON_RESTRICTED_TERM};
    answer_words_refusal price = {.text = core_str_from_cstr("cost 20 \xE2\x82\xAC"), .match_offset = 5u,
                                  .match_len = 6u, .reason = POSTING_REASON_FORBIDDEN_PRICE};
    answer_words_refusal marks = {.text = core_str_from_cstr("a \"hi\" b"), .match_offset = 2u, .match_len = 4u,
                                  .reason = POSTING_REASON_RESTRICTED_TERM};
    posting_view_buf buf = words_open();
    answer_words_text_refusal(&buf, &term);
    CHECK_EQ_STR(test, words_room,
                 "Refused: the text contains \"free drinks\", a word from the club's list. Change it, or remove the "
                 "word with posting_rule_set with kind term_remove.");
    buf = words_open();
    answer_words_text_refusal(&buf, &price);
    CHECK_EQ_STR(test, words_room,
                 "Refused: the text contains \"20 \xE2\x82\xAC\", and this channel takes no prices. Change it.");
    buf = words_open();
    answer_words_text_refusal(&buf, &marks);
    CHECK_EQ_STR(test, words_room,
                 "Refused: the text contains \"\\\"hi\\\"\", a word from the club's list. Change it, or remove the "
                 "word with posting_rule_set with kind term_remove.");
}

static void t_answer_words_text_refusal_fallback_and_period_line(ctest_t *test) {
    static const uint8_t post_id[EDITORIAL_ID_BYTES] = {6};
    char tiny[64];
    posting_view_buf buf = {.data = tiny, .cap = sizeof tiny - 1u};
    answer_words_refusal empty = {.text = core_str_from_cstr("20 EUR"), .match_offset = 0u, .match_len = 0u,
                                  .reason = POSTING_REASON_FORBIDDEN_PRICE};
    answer_words_item item = {.post_id = post_id, .reason = POSTING_REASON_FORBIDDEN_PRICE,
                              .quote = core_str_from_cstr("20 \xE2\x82\xAC")};
    uint16_t used = 0;
    memset(tiny, 0, sizeof tiny);
    answer_words_put_quoted(&buf, POSTING_REASON_FORBIDDEN_PRICE, core_str_from_cstr("1234567890"));
    CHECK_EQ_STR(test, tiny, "Refused: post text contains a forbidden price.");
    CHECK(test, !buf.overflow);
    buf = words_open();
    answer_words_text_refusal(&buf, &empty);
    CHECK_EQ_STR(test, words_room, "Refused: post text contains a forbidden price.");
    CHECK_EQ_STR(test, words_item(0, &item, &used) + 32, " 0 46 20 \xE2\x82\xAC\n");
    CHECK_EQ_STR(test, words_line("06000000000000000000000000000000 0 46 20 \xE2\x82\xAC") + 32,
                 " refused: Refused: the text contains \"20 \xE2\x82\xAC\", and this channel takes no prices. Change it.\n");
    CHECK_EQ_STR(test, words_item(EDITORIAL_POSTING_TAIL_MAX - 64u, &item, &used) + 32, " 0 46 20 \xE2\x82\xAC\n");
    item.quote = core_str_from_cstr("123456789012345678901234567890");
    CHECK_EQ_STR(test, words_item(EDITORIAL_POSTING_TAIL_MAX - 64u, &item, &used) + 32, " 0 46\n");
}

static void t_answer_words_count_the_later_drafts(ctest_t *test) {
    posting_view_buf buf = words_open();
    answer_words_drafts_later(&buf, 0u);
    CHECK_EQ_U64(test, buf.used, 0u);
    answer_words_drafts_later(&buf, 3u);
    CHECK_EQ_STR(test, words_room,
                 "drafts_later count=3 action=none (events after the planning window; their drafts come by themselves)\n");
}

CTEST_SUITE("answer_words",
            {"put_what_the_line_reader_reads", t_answer_words_put_what_the_line_reader_reads},
            {"find_the_approved_lines", t_answer_words_find_the_approved_lines},
            {"of_a_period_line", t_answer_words_of_a_period_line},
            {"write_and_read_every_reason", t_answer_words_write_and_read_every_reason},
            {"never_leave_a_reason_empty", t_answer_words_never_leave_a_reason_empty},
            {"of_a_single_answer", t_answer_words_of_a_single_answer},
            {"of_an_edit_during_a_call", t_answer_words_of_an_edit_during_a_call},
            {"of_a_shown_post", t_answer_words_of_a_shown_post},
            {"why_there_is_no_draft", t_answer_words_why_there_is_no_draft},
            {"say_why_a_text_was_kept", t_answer_words_say_why_a_text_was_kept},
            {"offer_the_new_time_first", t_answer_words_offer_the_new_time_first},
            {"name_the_changed_facts", t_answer_words_name_the_changed_facts},
            {"mark_every_line_of_a_new_text", t_answer_words_mark_every_line_of_a_new_text},
            {"leave_room_for_the_text_of_the_person", t_answer_words_leave_room_for_the_text_of_the_person},
            {"text_refusal_quotes_and_escapes", t_answer_words_text_refusal_quotes_and_escapes},
            {"text_refusal_fallback_and_period_line", t_answer_words_text_refusal_fallback_and_period_line},
            {"count_the_later_drafts", t_answer_words_count_the_later_drafts})
