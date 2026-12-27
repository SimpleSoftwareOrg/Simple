#include <string.h>

#include "apps/club/clubd/press_ask/src/press_ask_internal.h"
#include "apps/club/clubd/tests/page_press_ask_sheet_kit.h"
#include "ctest/ctest.h"
#include "lib/fmt/jdom/jdom.h"
#include "systems/posting/editorial/posting_fields/posting_fields.h"

enum { JUDGE_TEXT_LIMIT = 8192, JUDGE_LONG_ROW = 20000, JUDGE_ROWS = 4, JUDGE_BITS = 12, JUDGE_ARENA_BYTES = 65536 };

static const char judge_not_whole[] = "This post could not be read whole here. Look at it with Claude.";
static const char judge_too_long[] = "This post is longer than the page shows whole.";
static const char judge_unseen[] = "This post holds signs nobody can see. Look at it with Claude first.";
static const char judge_hash[] = "aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa";

static posting_view_facts judge_facts;
static press_ask_sheet judge_sheet;
static press_ask_ready judge_ready;
static posts_entry judge_stranger;
static char judge_text[JUDGE_TEXT_LIMIT + 1];
static char judge_rows[JUDGE_ROWS * (JUDGE_LONG_ROW + 1)];
static char judge_wide_row[PRESS_ASK_LINE_BYTES + 1];

static bool judge_start(void) {
    char post[POSTS_KIT_DIGITS + 1];
    uint8_t post_id[EDITORIAL_ID_BYTES];
    if (!sheet_kit_start() || !sheet_kit_compose("judge", "Two words.", post)) return false;
    if (!press_ask_load_facts(&clubd_kit_sim.memory.host, (int64_t)(hostsim_wall_ms(&clubd_kit_sim) / 1000), &judge_facts)) return false;
    if (!posting_fields_parse_hex(core_str_from_cstr(post), post_id, sizeof post_id)) return false;
    memset(&judge_sheet, 0, sizeof judge_sheet);
    judge_sheet.entry = posts_find(judge_facts.posts, post_id);
    judge_sheet.show.item.can_approve = 1u;
    judge_sheet.show.hash = core_str_from_cstr(judge_hash);
    judge_sheet.text = core_str_from_cstr("Two words.");
    judge_sheet.rows = core_str_from_cstr("state: draft\ntext:\nTwo words.");
    return judge_sheet.entry != NULL;
}

static const char *judge_words(void) {
    const pageserve_press press = {.seen = core_str_from_cstr(judge_hash)};
    const char *words = press_ask_judge_sheet(&judge_facts, &press, &judge_sheet);
    return words == NULL ? "" : words;
}

static void t_an_unread_part_refuses(ctest_t *test) {
    CHECK(test, judge_start());
    CHECK_EQ_STR(test, judge_words(), "");
    for (uint32_t bit = 0; bit < JUDGE_BITS; bit++) {
        uint32_t unread = 1u << bit;
        if (unread == POSTING_COLUMNS_UNREAD_PRICES || unread == POSTING_COLUMNS_UNREAD_DAY) continue;
        judge_sheet.show.unread = unread;
        CHECK_EQ_STR(test, judge_words(), judge_not_whole);
    }
}

static void t_unread_prices_alone_do_not_refuse(ctest_t *test) {
    CHECK(test, judge_start());
    judge_sheet.show.unread = POSTING_COLUMNS_UNREAD_PRICES;
    CHECK_EQ_STR(test, judge_words(), "");
}

static void t_an_unread_day_alone_does_not_refuse(ctest_t *test) {
    CHECK(test, judge_start());
    judge_sheet.show.unread = POSTING_COLUMNS_UNREAD_DAY;
    CHECK_EQ_STR(test, judge_words(), "");
}

static void t_a_sheet_that_overflowed_refuses(ctest_t *test) {
    CHECK(test, judge_start());
    judge_sheet.overflow = true;
    CHECK_EQ_STR(test, judge_words(), judge_not_whole);
}

static void t_a_post_without_approval_facts_refuses(ctest_t *test) {
    CHECK(test, judge_start());
    judge_stranger = *judge_sheet.entry;
    memset(judge_stranger.post_id, 0xEE, sizeof judge_stranger.post_id);
    judge_sheet.entry = &judge_stranger;
    CHECK_EQ_STR(test, judge_words(), judge_not_whole);
}

static void t_a_text_over_the_limit_refuses(ctest_t *test) {
    CHECK(test, judge_start());
    memset(judge_text, 'a', sizeof judge_text);
    judge_sheet.text = (core_str_t){.ptr = judge_text, .len = JUDGE_TEXT_LIMIT};
    CHECK_EQ_STR(test, judge_words(), "");
    judge_sheet.text.len = JUDGE_TEXT_LIMIT + 1u;
    CHECK_EQ_STR(test, judge_words(), judge_too_long);
}

static const char *judge_written(core_str_t rows) {
    const press_ask_card card = {.number = core_str_from_cstr("01"), .facts = &judge_facts, .sheet = &judge_sheet};
    judge_sheet.rows = rows;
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
        judge_sheet.rows = core_str_from_cstr(judge_signed_rows[index]);
        CHECK_EQ_STR(test, judge_words(), judge_unseen);
    }
}

static void t_a_sign_in_a_left_out_row_does_not_refuse(ctest_t *test) {
    CHECK(test, judge_start());
    judge_sheet.rows = core_str_from_cstr("written: by per\xe2\x80\x8bson 1\ntext:\nTwo words.");
    CHECK_EQ_STR(test, judge_words(), "");
}

static void t_an_emoji_with_its_joiner_does_not_refuse(ctest_t *test) {
    CHECK(test, judge_start());
    judge_sheet.rows = core_str_from_cstr("title: \xf0\x9f\x91\xa8\xe2\x80\x8d\xf0\x9f\x91\xa9 night\ntext:\nTwo words.");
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
    judge_sheet.text = (core_str_t){0};
    CHECK_EQ_STR(test, judge_written(core_str_from_cstr("button: none\ntext: none")), "");
    core_arena_init(&arena, room, sizeof room);
    core_str_t answer = {.ptr = judge_ready.bytes, .len = judge_ready.len};
    CHECK_EQ_I64(test, json_parse(&arena, answer, NULL, &root, NULL), JSON_OK);
    CHECK_EQ_U64(test, json_len(root), 8);
    CHECK(test, json_obj_get(root, core_str_from_cstr("text")) == NULL);
    CHECK(test, json_get_str(json_at(json_obj_get(root, core_str_from_cstr("more")), 0), &first));
    CHECK_EQ_MEM(test, first.ptr, first.len, "Text: none", strlen("Text: none"));
}

CTEST_SUITE("clubd_page_press_ask_sheet_judge", {"an_unread_part_refuses", t_an_unread_part_refuses},
            {"unread_prices_alone_do_not_refuse", t_unread_prices_alone_do_not_refuse},
            {"an_unread_day_alone_does_not_refuse", t_an_unread_day_alone_does_not_refuse},
            {"a_sheet_that_overflowed_refuses", t_a_sheet_that_overflowed_refuses},
            {"a_post_without_approval_facts_refuses", t_a_post_without_approval_facts_refuses},
            {"a_text_over_the_limit_refuses", t_a_text_over_the_limit_refuses},
            {"an_answer_that_does_not_fit_is_not_written", t_an_answer_that_does_not_fit_is_not_written},
            {"a_row_wider_than_a_line_is_not_written", t_a_row_wider_than_a_line_is_not_written},
            {"a_hidden_sign_in_a_shown_row_refuses", t_a_hidden_sign_in_a_shown_row_refuses},
            {"a_sign_in_a_left_out_row_does_not_refuse", t_a_sign_in_a_left_out_row_does_not_refuse},
            {"an_emoji_with_its_joiner_does_not_refuse", t_an_emoji_with_its_joiner_does_not_refuse},
            {"the_writer_never_shows_a_cleaned_row", t_the_writer_never_shows_a_cleaned_row},
            {"a_post_without_a_text_has_no_text_field", t_a_post_without_a_text_has_no_text_field})
