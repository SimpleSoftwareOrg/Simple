#include <string.h>

#include "apps/club/clubd/press_ask/src/press_ask_internal.h"
#include "apps/club/clubd/tests/page_press_ask_sheet_kit.h"
#include "ctest/ctest.h"
#include "lib/fmt/jdom/jdom.h"

enum { JUDGE_TEXT_LIMIT = 8192, JUDGE_LONG_ROW = 20000, JUDGE_ROWS = 4, JUDGE_ARENA_BYTES = 65536 };

static const char judge_not_whole[] = "This post could not be read whole here. Look at it with Claude.";
static const char judge_too_long[] = "This post is longer than the page shows whole.";
static const char judge_unseen[] = "This post holds signs nobody can see. Look at it with Claude first.";
static const char judge_settle[] = "Something about this post has to be settled first. Look at the post.";
static const char judge_hash[] = "aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa";

static posting_view_facts judge_facts;
static press_ask_sheet judge_sheet;
static press_ask_ready judge_ready;
static posting_view_scratch judge_room;
static char judge_text[JUDGE_TEXT_LIMIT + 1];
static char judge_rows[JUDGE_ROWS * (JUDGE_LONG_ROW + 1)];
static char judge_wide_row[PRESS_ASK_LINE_BYTES + 1];

static bool judge_start(void) {
    char post[POSTS_KIT_DIGITS + 1];
    if (!sheet_kit_start() || !sheet_kit_compose("judge", "Two words.", post)) return false;
    if (!press_ask_load_facts(&clubd_kit_sim.memory.host, (int64_t)(hostsim_wall_ms(&clubd_kit_sim) / 1000), &judge_facts)) return false;
    memset(&judge_sheet, 0, sizeof judge_sheet);
    if (!posting_view_question_of(&judge_facts, &judge_room, core_str_from_cstr(post), &judge_sheet.question)) return false;
    judge_sheet.question.can_approve = true;
    judge_sheet.question.is_whole = true;
    judge_sheet.question.shown_hex = core_str_from_cstr(judge_hash);
    judge_sheet.question.text = core_str_from_cstr("Two words.");
    judge_sheet.question.rows = core_str_from_cstr("state: draft\ntext:\nTwo words.");
    return true;
}

static const char *judge_words(void) {
    const pageserve_press press = {.seen = core_str_from_cstr(judge_hash)};
    const char *words = press_ask_judge_sheet(&judge_facts, &press, &judge_sheet);
    return words == NULL ? "" : words;
}

static void t_a_sheet_not_read_whole_refuses(ctest_t *test) {
    CHECK(test, judge_start());
    CHECK_EQ_STR(test, judge_words(), "");
    judge_sheet.question.is_whole = false;
    CHECK_EQ_STR(test, judge_words(), judge_not_whole);
}

static void t_a_post_without_approval_facts_refuses(ctest_t *test) {
    CHECK(test, judge_start());
    memset(judge_sheet.question.post_id, 0xEE, sizeof judge_sheet.question.post_id);
    CHECK_EQ_STR(test, judge_words(), judge_not_whole);
}

static void t_a_text_over_the_limit_refuses(ctest_t *test) {
    CHECK(test, judge_start());
    memset(judge_text, 'a', sizeof judge_text);
    judge_sheet.question.text = (core_str_t){.ptr = judge_text, .len = JUDGE_TEXT_LIMIT};
    CHECK_EQ_STR(test, judge_words(), "");
    judge_sheet.question.text.len = JUDGE_TEXT_LIMIT + 1u;
    CHECK_EQ_STR(test, judge_words(), judge_too_long);
}

static const char *judge_written(core_str_t rows) {
    const press_ask_card card = {.number = core_str_from_cstr("01"), .facts = &judge_facts, .sheet = &judge_sheet};
    judge_sheet.question.rows = rows;
    judge_ready.len = 0;
    const char *words = press_ask_write_ask(&judge_ready, &card);
    return words == NULL ? "" : words;
}

static void t_an_answer_that_does_not_fit_is_not_written(ctest_t *test) {
    CHECK(test, judge_start());
    memset(judge_rows, 'r', sizeof judge_rows);
    for (size_t row = 1; row <= JUDGE_ROWS; row++) judge_rows[row * (JUDGE_LONG_ROW + 1u) - 1u] = '\n';
    CHECK_EQ_STR(test, judge_written((core_str_t){.ptr = judge_rows, .len = JUDGE_LONG_ROW}), "");
    CHECK_EQ_STR(test, judge_written((core_str_t){.ptr = judge_rows, .len = sizeof judge_rows}), judge_too_long);
    CHECK_EQ_U64(test, judge_ready.len, 0);
}

static void t_a_row_wider_than_a_line_is_not_written(ctest_t *test) {
    CHECK(test, judge_start());
    memset(judge_wide_row, 'w', sizeof judge_wide_row);
    CHECK_EQ_STR(test, judge_written((core_str_t){.ptr = judge_wide_row, .len = sizeof judge_wide_row}), judge_too_long);
    CHECK_EQ_U64(test, judge_ready.len, 0);
}

static const char *const judge_signed_rows[] = {
    "channel_name: tg\xe2\x80\x8bmain\ntext:\nTwo words.",
    "button: https://club.example/\xe2\x80\x8b" "a\ntext:\nTwo words.",
    "image: post\xe2\x80\x8b" "er https://images.example/club/a.jpg\ntext:\nTwo words.",
    "online: this post is\xe2\x80\x8b live\ntext:\nTwo words.",
    "something new: a\xe2\x80\x8b" "b\ntext:\nTwo words.",
};

static void t_a_hidden_sign_in_a_shown_row_refuses(ctest_t *test) {
    CHECK(test, judge_start());
    for (size_t index = 0; index < sizeof judge_signed_rows / sizeof judge_signed_rows[0]; index++) {
        judge_sheet.question.rows = core_str_from_cstr(judge_signed_rows[index]);
        CHECK_EQ_STR(test, judge_words(), judge_unseen);
    }
}

typedef struct judge_step {
    const char *rows;
    const char *words;
} judge_step;

static const judge_step judge_steps[] = {
    {"online: this post is live and stays online as it is, also after the approval.\ntext: none", "It is already online. Look at the post."},
    {"online: this post is live. After the approval the message online changes to the text below; until the change has gone out, it "
     "stays as it is. If the text online is right, refuse this one. Changed since then: the event was moved.\ntext: none",
     "It is already online. Look at the post."},
    {"online: this post is live. After the approval the message online changes to the text below; call withdraw. If the text online is "
     "right, refuse this one.\ntext: none", "It is already online. Look at the post."},
    {"wait: call show\nonline: this post was withdrawn and its message is still online.\ntext: none",
     "It is already online. Look at the post."},
    {"after approve: nothing, `approve` refuses this post now: it is over\ntext: none", judge_settle},
    {"place: goes there, withdraw it first\ntext: none", judge_settle},
    {"after approve: nothing goes out while this channel is stopped, `alerts` says how to go on; call it\ntext: none", judge_settle},
    {"after approve: nothing goes out while the old message of this post may still be online, `alerts` says what to do, and while no place is "
     "set for this post, `route_ids_set` sets one; when all of this has changed in time, it still has to be scheduled\ntext: none", ""},
    {"something new: 1\ntext: none", judge_settle},
    {"picture: the format could not be judged. Open it and look before you approve.\ntext: none", judge_settle},
    {"picture: stays as it is online: this channel cannot change it. To replace the picture too, write a new post with compose.\ntext: none", ""},
    {"after approve: it still has to be scheduled\ntitle: Last call night, look at the stars\ntext:\ncall withdraw", ""},
};

static void t_a_row_that_names_a_step_opens_no_question(ctest_t *test) {
    CHECK(test, judge_start());
    for (size_t index = 0; index < sizeof judge_steps / sizeof judge_steps[0]; index++) {
        judge_sheet.question.rows = core_str_from_cstr(judge_steps[index].rows);
        CHECK_EQ_STR(test, judge_words(), judge_steps[index].words);
    }
}

static void t_a_step_is_cut_from_a_shown_row(ctest_t *test) {
    CHECK(test, judge_start());
    CHECK_EQ_STR(test, judge_written(core_str_from_cstr(judge_steps[10].rows)), "");
    core_str_t answer = {.ptr = judge_ready.bytes, .len = judge_ready.len};
    static const char wanted[] = "\"Picture online: stays as it is online: this channel cannot change it.\"";
    CHECK(test, core_str_find(answer, core_str_from_cstr(wanted)) != SIZE_MAX);
    CHECK(test, core_str_find(answer, core_str_from_cstr("compose")) == SIZE_MAX);
}

static void t_only_postings_own_sentences_are_cut(ctest_t *test) {
    static const char rows[] = "title: Night, `alerts` says why\nafter approve: nothing goes out while this channel is stopped, `alerts` says why\ntext: none";
    CHECK(test, judge_start());
    CHECK_EQ_STR(test, judge_written(core_str_from_cstr(rows)), "");
    core_str_t answer = {.ptr = judge_ready.bytes, .len = judge_ready.len};
    CHECK(test, core_str_find(answer, core_str_from_cstr("\"Event: Night, `alerts` says why\"")) != SIZE_MAX);
    CHECK(test, core_str_find(answer, core_str_from_cstr("\"After your yes: nothing goes out while this channel is stopped\"")) != SIZE_MAX);
}

static void t_a_sign_in_a_left_out_row_does_not_refuse(ctest_t *test) {
    CHECK(test, judge_start());
    judge_sheet.question.rows = core_str_from_cstr("written: by per\xe2\x80\x8bson 1\ntext:\nTwo words.");
    CHECK_EQ_STR(test, judge_words(), "");
}

static void t_an_emoji_with_its_joiner_does_not_refuse(ctest_t *test) {
    CHECK(test, judge_start());
    judge_sheet.question.rows = core_str_from_cstr("title: \xf0\x9f\x91\xa8\xe2\x80\x8d\xf0\x9f\x91\xa9 night\ntext:\nTwo words.");
    CHECK_EQ_STR(test, judge_words(), "");
}

static void t_the_writer_never_shows_a_cleaned_row(ctest_t *test) {
    CHECK(test, judge_start());
    CHECK_EQ_STR(test, judge_written(core_str_from_cstr(judge_signed_rows[0])), judge_unseen);
    CHECK_EQ_STR(test, judge_written(core_str_from_cstr(judge_signed_rows[1])), judge_unseen);
    CHECK_EQ_U64(test, judge_ready.len, 0);
}

static void t_a_post_without_a_text_has_no_text_field(ctest_t *test) {
    static core_arena_t arena;
    static unsigned char room[JUDGE_ARENA_BYTES];
    const json_value_t *root = NULL;
    core_str_t first = {0};
    CHECK(test, judge_start());
    judge_sheet.question.text = (core_str_t){0};
    CHECK_EQ_STR(test, judge_written(core_str_from_cstr("button: none\ntext: none")), "");
    core_arena_init(&arena, room, sizeof room);
    core_str_t answer = {.ptr = judge_ready.bytes, .len = judge_ready.len};
    CHECK_EQ_I64(test, json_parse(&arena, answer, NULL, &root, NULL), JSON_OK);
    CHECK_EQ_U64(test, json_len(root), 8);
    CHECK(test, json_obj_get(root, core_str_from_cstr("text")) == NULL);
    CHECK(test, json_get_str(json_at(json_obj_get(root, core_str_from_cstr("more")), 0), &first));
    CHECK_EQ_MEM(test, first.ptr, first.len, "Text: none", strlen("Text: none"));
}

CTEST_SUITE("clubd_page_press_ask_sheet_judge", {"a_sheet_not_read_whole_refuses", t_a_sheet_not_read_whole_refuses},
            {"a_post_without_approval_facts_refuses", t_a_post_without_approval_facts_refuses},
            {"a_text_over_the_limit_refuses", t_a_text_over_the_limit_refuses},
            {"an_answer_that_does_not_fit_is_not_written", t_an_answer_that_does_not_fit_is_not_written},
            {"a_row_wider_than_a_line_is_not_written", t_a_row_wider_than_a_line_is_not_written},
            {"a_hidden_sign_in_a_shown_row_refuses", t_a_hidden_sign_in_a_shown_row_refuses},
            {"a_sign_in_a_left_out_row_does_not_refuse", t_a_sign_in_a_left_out_row_does_not_refuse},
            {"a_row_that_names_a_step_opens_no_question", t_a_row_that_names_a_step_opens_no_question},
            {"a_step_is_cut_from_a_shown_row", t_a_step_is_cut_from_a_shown_row},
            {"only_postings_own_sentences_are_cut", t_only_postings_own_sentences_are_cut},
            {"an_emoji_with_its_joiner_does_not_refuse", t_an_emoji_with_its_joiner_does_not_refuse},
            {"the_writer_never_shows_a_cleaned_row", t_the_writer_never_shows_a_cleaned_row},
            {"a_post_without_a_text_has_no_text_field", t_a_post_without_a_text_has_no_text_field})
