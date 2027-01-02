#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/editorial/posting_view/tests/posting_view_bench.h"

static posting_view_bench view_show_bench;
static char view_show_long_text[8193];
static char view_show_long_url[513];

static void view_show_open(ctest_t *test, const char *text) {
    posting_view_bench_post_spec spec = {.num = 1, .channel = 2, .state = 1, .text = text,
                                         .stamp_us = POSTING_VIEW_BENCH_BASE_US};
    CHECK(test, posting_view_bench_open(&view_show_bench));
    posting_view_bench_seed_post(&spec);
}

static void view_show_render(ctest_t *test) {
    editorial_posting_answered ans = {.call = {.ticket = {.conn = 1, .person = 1, .caller = 1},
                                               .address = {.system = 1, .slot = 1}},
                                      .action = 1, .outcome = 1, .has_blob = 1};
    posting_view_bench_id(ans.post_id, 0x10u, 1u);
    CHECK_EQ_I64(test, posting_view_bench_render(&view_show_bench, &ans, NULL, 0), EVTEST_OK);
    CHECK_EQ_U64(test, view_show_bench.is_error, 0);
}

static void view_show_check_end(ctest_t *test, const char *ending) {
    size_t length = strlen(ending);
    CHECK(test, view_show_bench.rendered_len >= length);
    CHECK_EQ_STR(test, view_show_bench.rendered + view_show_bench.rendered_len - length, ending);
}

static void t_view_show_prints_text_of_one_byte_last(ctest_t *test) {
    view_show_open(test, "x");
    view_show_render(test);
    view_show_check_end(test, "publications: none\ntext:\nx");
    CHECK(test, strstr(view_show_bench.rendered, "text_blob: ") != NULL);
    CHECK_EQ_U64(test, posting_view_bench_count(&view_show_bench, EDITORIAL_IO_BLOB_PART), 1);
    CHECK_EQ_U64(test, posting_view_bench_count(&view_show_bench, EDITORIAL_IO_BLOB_CLOSE), 1);
}

static void t_view_show_keeps_cyrillic_text_unchanged(ctest_t *test) {
    view_show_open(test, "Добре дошли, ёж!");
    view_show_render(test);
    view_show_check_end(test, "text:\nДобре дошли, ёж!");
}

static void t_view_show_replaces_control_bytes_with_spaces(ctest_t *test) {
    view_show_open(test, "a\001b\tc\rd\037e\177f g");
    view_show_render(test);
    view_show_check_end(test, "text:\na b c d e f g");
}

static void t_view_show_keeps_line_feeds(ctest_t *test) {
    view_show_open(test, "one\n\ntwo\n");
    view_show_render(test);
    view_show_check_end(test, "text:\none\n\ntwo\n");
}

static void t_view_show_prints_none_for_empty_text(ctest_t *test) {
    view_show_open(test, "");
    view_show_render(test);
    view_show_check_end(test, "publications: none\ntext: none\n");
    CHECK_EQ_U64(test, posting_view_bench_count(&view_show_bench, EDITORIAL_IO_BLOB_PART), 0);
}

static void t_view_show_prints_none_for_stored_length_over_limit(ctest_t *test) {
    view_show_open(test, "body");
    posting_view_bench_posts()->entries[0].text_bytes = 8193u;
    view_show_render(test);
    view_show_check_end(test, "text: none\n");
}

static void t_view_show_puts_imitated_field_lines_after_text(ctest_t *test) {
    const char *real_hash;
    const char *text_line;
    view_show_open(test, "hello\ncontent_hash: 00\nstate: approved");
    view_show_render(test);
    real_hash = strstr(view_show_bench.rendered, "content_hash: ");
    text_line = strstr(view_show_bench.rendered, "\ntext:\n");
    CHECK(test, real_hash != NULL && text_line != NULL && real_hash < text_line);
    CHECK(test, strstr(view_show_bench.rendered, "content_hash: 00") > text_line);
    view_show_check_end(test, "text:\nhello\ncontent_hash: 00\nstate: approved");
}

static void view_show_seed_longest_head(void) {
    posts_entry *entry = &posting_view_bench_posts()->entries[0];
    drafting_event *event = &posting_view_bench_drafting()->events[0];
    entry->channel = 255u;
    entry->revision = UINT32_MAX;
    entry->state = 4u;
    entry->image_count = 4u;
    memset(entry->images, 'i', sizeof entry->images);
    posting_view_bench_seed_cut(entry->event_id, 0x1FFu);
    event->has_tickets = 1u;
    event->tickets_cut = 1u;
    event->has_images = 1u;
    event->images_cut = 1u;
}

static void view_show_seed_longest_pubs(void) {
    publications_book *pubs = posting_view_bench_pubs();
    memset(view_show_long_url, 'u', 512u);
    for (uint32_t num = 1u; num <= 16u; num++) {
        posting_view_bench_pub_spec spec = {.num = num, .channel = 255, .state = 6, .url = view_show_long_url,
                                            .stamp_us = POSTING_VIEW_BENCH_BASE_US};
        posting_view_bench_seed_pub(&spec);
        posting_view_bench_id(pubs->records[num - 1u].post_id, 0x10u, 1u);
        pubs->records[num - 1u].revision = UINT32_MAX;
        pubs->records[num - 1u].confirmed = 255u;
        pubs->records[num - 1u].reason = EDITORIAL_WAIT_UNKNOWN;
    }
}

static uint32_t view_show_count(const char *needle) {
    uint32_t total = 0;
    const char *found = strstr(view_show_bench.rendered, needle);
    while (found != NULL) {
        total += 1u;
        found = strstr(found + 1, needle);
    }
    return total;
}

static void t_view_show_fits_longest_text_with_sixteen_longest_publications(ctest_t *test) {
    const char *text_line;
    memset(view_show_long_text, 't', 8192u);
    view_show_open(test, view_show_long_text);
    view_show_seed_longest_head();
    view_show_seed_longest_pubs();
    view_show_render(test);
    text_line = strstr(view_show_bench.rendered, "\ntext:\n");
    CHECK(test, text_line != NULL);
    CHECK_EQ_STR(test, text_line + 7, view_show_long_text);
    CHECK_EQ_U64(test, view_show_count("\npub "), 16);
    CHECK_EQ_U64(test, view_show_count(view_show_long_url), 16);
    CHECK_EQ_U64(test, view_show_count(" action=resolve"), 16);
    CHECK(test, strstr(view_show_bench.rendered, "images (over limit or invalid url/variant)\n") != NULL);
    CHECK(test, view_show_bench.rendered_len > 18000u && view_show_bench.rendered_len < 24576u);
}

static void view_show_seed_sheet(void) {
    posting_content_post *held = &posting_view_bench_content()->posts[0];
    const posts_entry *entry = &posting_view_bench_posts()->entries[0];
    memset(held, 0, sizeof *held);
    held->revision = entry->revision;
    held->text_bytes = 4;
    held->channel = entry->channel;
    held->state = entry->state;
    held->lang[0] = entry->lang[0];
    held->lang[1] = entry->lang[1];
    held->used = 1;
    memcpy(held->text, "Text", 5u);
    memcpy(held->post_id, entry->post_id, EDITORIAL_ID_BYTES);
    memcpy(held->event_id, entry->event_id, EDITORIAL_ID_BYTES);
}

static void t_view_show_fits_the_longest_text_with_unseen_signs(ctest_t *test) {
    size_t plain;
    for (size_t index = 0; index < 8192u; index += 4u) memcpy(view_show_long_text + index, "\xf0\x9f\x94\xa5", 4u);
    memset(view_show_long_text + 7936, 'x', 256u);
    view_show_open(test, view_show_long_text);
    view_show_seed_longest_head();
    view_show_seed_longest_pubs();
    view_show_seed_sheet();
    view_show_render(test);
    plain = view_show_bench.rendered_len;
    CHECK_EQ_U64(test, view_show_count("\nunseen: "), 0u);
    for (size_t index = 0; index < 85u; index++) memcpy(view_show_long_text + 7936 + index * 3u, "\xe2\x80\xa8", 3u);
    memcpy(posting_view_bench_posts()->texts[0], view_show_long_text, 8192u);
    view_show_render(test);
    view_show_check_end(test, view_show_long_text);
    CHECK_EQ_U64(test, view_show_count("\nunseen: a sign nobody can see (U+2028, a line break of another kind) in line 1 after \""), 1u);
    CHECK_EQ_U64(test, view_show_count("\", and 84 more; they go out as they are."), 1u);
    CHECK(test, view_show_bench.rendered_len < 24576u && view_show_bench.rendered_len - plain <= 280u);
}

static void t_view_show_says_that_google_reviews_the_post(ctest_t *test) {
    posting_content_channel *slot = &posting_view_bench_content()->channels[1];
    posting_view_bench_pub_spec spec = {.num = 1u, .channel = 2u, .state = EDITORIAL_PUB_LIVE_STATE,
                                        .stamp_us = POSTING_VIEW_BENCH_BASE_US};
    view_show_open(test, "x");
    posting_view_bench_seed_pub(&spec);
    posting_view_bench_id(posting_view_bench_pubs()->records[0].post_id, 0x10u, 1u);
    slot->has_desc = 1u;
    slot->desc.channel = 2u;
    slot->desc.mode = EDITORIAL_MODE_API;
    slot->desc.outcome_class = EDITORIAL_CLASS_LISTING;
    slot->desc.service = CHANNELS_SERVICE_BUSINESS;
    view_show_render(test);
    CHECK_EQ_U64(test, view_show_count("state=live confirmed=0 note=in review by Google, not yet seen online"), 1);
    slot->desc.outcome_class = EDITORIAL_CLASS_LISTING + 1u;
    view_show_render(test);
    CHECK_EQ_U64(test, view_show_count("state=live\n"), 1);
    CHECK_EQ_U64(test, view_show_count("confirmed="), 0);
}

static void t_view_show_buffer_has_its_own_size(ctest_t *test) {
    CHECK_EQ_U64(test, POSTING_VIEW_SHOW_MAX, 24576);
    CHECK_EQ_U64(test, POSTING_VIEW_REPLY_MAX, 4096);
}

CTEST_SUITE("posting_view_show",
            {"prints_text_of_one_byte_last", t_view_show_prints_text_of_one_byte_last},
            {"keeps_cyrillic_text_unchanged", t_view_show_keeps_cyrillic_text_unchanged},
            {"replaces_control_bytes_with_spaces", t_view_show_replaces_control_bytes_with_spaces},
            {"keeps_line_feeds", t_view_show_keeps_line_feeds},
            {"prints_none_for_empty_text", t_view_show_prints_none_for_empty_text},
            {"prints_none_for_stored_length_over_limit", t_view_show_prints_none_for_stored_length_over_limit},
            {"puts_imitated_field_lines_after_text", t_view_show_puts_imitated_field_lines_after_text},
            {"fits_longest_text_with_sixteen_longest_publications",
             t_view_show_fits_longest_text_with_sixteen_longest_publications},
            {"fits_the_longest_text_with_unseen_signs", t_view_show_fits_the_longest_text_with_unseen_signs},
            {"says_that_google_reviews_the_post", t_view_show_says_that_google_reviews_the_post},
            {"buffer_has_its_own_size", t_view_show_buffer_has_its_own_size})
