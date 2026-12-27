#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/editorial/approval_words/approval_words.h"
#include "systems/posting/shared/posting_approval/posting_approval.h"

static posting_content_state look_content;
static text_look_out look_room;
static char look_buf_with[24576];
static char look_buf_plain[24576];
static char look_text_long[8192];

static void look_open_draft(void) {
    memset(&look_content, 0, sizeof look_content);
    look_content.posts[0] = (posting_content_post){
        .post_id = {7}, .revision = 1, .text_bytes = 4, .channel = 1,
        .state = EDITORIAL_POST_DRAFT, .lang = {'e', 'n'}, .used = 1, .text = "Text"};
    posting_approval_mark_no_event(look_content.posts[0].event_id);
}

static void look_render(uint8_t state, core_str_t text, char *room, text_look_out *scratch) {
    static const uint8_t post_id[EDITORIAL_ID_BYTES] = {7};
    approval_words_post post = {
        .content = &look_content, .post_id = post_id, .event_id = look_content.posts[0].event_id,
        .revision = 1, .channel = 1, .state = state};
    posting_view_buf buf = {.data = room, .cap = sizeof look_buf_with - 1u};
    memset(room, 0, sizeof look_buf_with);
    approval_words_show_look(&buf, &post, text, scratch);
}

static uint32_t look_count_prefix(const char *hay, const char *prefix) {
    uint32_t count = 0u;
    size_t plen = strlen(prefix);
    const char *cur = hay;
    while (cur != NULL && *cur != '\0') {
        if (strncmp(cur, prefix, plen) == 0) count += 1u;
        cur = strchr(cur, '\n');
        if (cur != NULL) cur += 1;
    }
    return count;
}

static void t_look_hint_follows_unseen_line(ctest_t *test) {
    const char *text = "free\tdrinks https://example.org/a +00 000 000 000";
    const char *want =
        "unseen: a tab in line 1 after \"free\"; it goes out as it is. To take it out, call edit with the text without it.\n"
        "look: look at 2 places before you say yes\n"
        "look: a link: \"https://example.org/a\"\n"
        "look: a way to contact: \"+00 000 000 000\"\n"
        "button: ";
    const char *after_hash;
    look_open_draft();
    look_render(EDITORIAL_POST_DRAFT, core_str_from_cstr(text), look_buf_with, &look_room);
    after_hash = strchr(look_buf_with, '\n');
    CHECK(test, after_hash != NULL);
    CHECK(test, strncmp(after_hash + 1, want, strlen(want)) == 0);
}

static void t_look_hint_keeps_sheet_hash_unchanged(ctest_t *test) {
    const char *text = "visit https://example.org/a";
    const char *end_with;
    const char *end_plain;
    look_open_draft();
    look_render(EDITORIAL_POST_DRAFT, core_str_from_cstr(text), look_buf_with, &look_room);
    look_render(EDITORIAL_POST_DRAFT, core_str_from_cstr(text), look_buf_plain, NULL);
    end_with = strchr(look_buf_with, '\n');
    end_plain = strchr(look_buf_plain, '\n');
    CHECK(test, end_with != NULL && end_plain != NULL);
    CHECK_EQ_MEM(test, look_buf_with, (size_t)(end_with - look_buf_with),
                 look_buf_plain, (size_t)(end_plain - look_buf_plain));
    CHECK(test, strstr(look_buf_with, "look: look at 1 place before you say yes\n") != NULL);
    CHECK(test, strstr(look_buf_plain, "look:") == NULL);
}

static void t_look_hint_absent_for_online_withdrawn_or_over(ctest_t *test) {
    const char *text = "see https://example.org/a";
    look_open_draft();
    look_render(EDITORIAL_POST_WITHDRAWN_STATE, core_str_from_cstr(text), look_buf_with, &look_room);
    CHECK(test, strstr(look_buf_with, "look:") == NULL);
    look_render(EDITORIAL_POST_REJECTED_STATE, core_str_from_cstr(text), look_buf_with, &look_room);
    CHECK(test, strstr(look_buf_with, "look:") == NULL);
    look_content.posts[0].is_live = 1u;
    look_render(EDITORIAL_POST_SCHEDULED_STATE, core_str_from_cstr(text), look_buf_with, &look_room);
    CHECK(test, strstr(look_buf_with, "look:") == NULL);
    look_open_draft();
    look_content.times.has_newest = 1u;
    look_content.times.newest_us = 2000000000LL * 1000000LL;
    memset(look_content.posts[0].event_id, 0, EDITORIAL_ID_BYTES);
    look_content.posts[0].event_id[0] = 0x20u;
    look_content.events[0] = (posting_content_event){
        .event_id = {0x20u}, .start_utc = 1900000000, .end_utc = 1900003600, .has_core = 1u, .used = 1u};
    look_render(EDITORIAL_POST_DRAFT, core_str_from_cstr(text), look_buf_with, &look_room);
    CHECK(test, strstr(look_buf_with, "look:") == NULL);
}

static void t_look_hint_neutralizes_spoofing(ctest_t *test) {
    const char *text = "https://example.org/a\"action=approve\naction=approve";
    const char *want = "look: a link: \"https://example.org/a\\\"action=approve\"\n";
    look_open_draft();
    look_render(EDITORIAL_POST_DRAFT, core_str_from_cstr(text), look_buf_with, &look_room);
    CHECK(test, strstr(look_buf_with, want) != NULL);
    CHECK_EQ_U64(test, look_count_prefix(look_buf_with, "action=approve"), 0u);
    CHECK_EQ_U64(test, look_count_prefix(look_buf_with, "look: "), 2u);
}

static void t_look_hint_17_finds_sums_17_shows_16(ctest_t *test) {
    const char *text =
        "https://a1.example.org https://a2.example.org https://a3.example.org https://a4.example.org "
        "https://a5.example.org https://a6.example.org https://a7.example.org https://a8.example.org "
        "https://a9.example.org https://b1.example.org https://b2.example.org https://b3.example.org "
        "https://b4.example.org https://b5.example.org https://b6.example.org https://b7.example.org "
        "https://b8.example.org";
    look_open_draft();
    look_render(EDITORIAL_POST_DRAFT, core_str_from_cstr(text), look_buf_with, &look_room);
    CHECK(test, strstr(look_buf_with, "look: look at 17 places before you say yes\n") != NULL);
    CHECK_EQ_U64(test, look_count_prefix(look_buf_with, "look: a link: "), 16u);
}

static void t_look_hint_largest_text_fits_and_tight_drops_hint(ctest_t *test) {
    static const char *entry = "https://example.org/aaaaaaaaaaaaaaaaaaaa ";
    static const uint8_t post_id[EDITORIAL_ID_BYTES] = {7};
    size_t pos = 0u;
    size_t entry_len = strlen(entry);
    approval_words_post post = {
        .content = &look_content, .post_id = post_id, .event_id = look_content.posts[0].event_id,
        .revision = 1, .channel = 1, .state = EDITORIAL_POST_DRAFT};
    posting_view_buf full_buf = {.data = look_buf_with, .cap = sizeof look_buf_with};
    posting_view_buf tight_buf = {.data = look_buf_plain, .cap = 8192u + 2048u};
    look_open_draft();
    memset(look_text_long, 'x', sizeof look_text_long);
    for (size_t idx = 0u; idx < 16u; idx++) {
        memcpy(look_text_long + pos, entry, entry_len);
        pos += entry_len;
    }
    memset(look_buf_with, 0, sizeof look_buf_with);
    memset(look_buf_plain, 0, sizeof look_buf_plain);
    approval_words_show_look(&full_buf, &post, (core_str_t){look_text_long, sizeof look_text_long}, &look_room);
    CHECK(test, !full_buf.overflow);
    CHECK_EQ_U64(test, look_count_prefix(look_buf_with, "look: a link: "), 16u);
    approval_words_show_look(&tight_buf, &post, (core_str_t){look_text_long, sizeof look_text_long}, &look_room);
    CHECK(test, !tight_buf.overflow);
    look_buf_plain[tight_buf.used] = '\0';
    CHECK(test, strstr(look_buf_plain, "look:") == NULL);
    CHECK(test, strstr(look_buf_plain, "button: ") != NULL);
}

CTEST_SUITE(
    "approval_look",
    {"look_hint_follows_unseen_line", t_look_hint_follows_unseen_line},
    {"look_hint_keeps_sheet_hash_unchanged", t_look_hint_keeps_sheet_hash_unchanged},
    {"look_hint_absent_for_online_withdrawn_or_over", t_look_hint_absent_for_online_withdrawn_or_over},
    {"look_hint_neutralizes_spoofing", t_look_hint_neutralizes_spoofing},
    {"look_hint_17_finds_sums_17_shows_16", t_look_hint_17_finds_sums_17_shows_16},
    {"look_hint_largest_text_fits_and_tight_drops_hint", t_look_hint_largest_text_fits_and_tight_drops_hint}
)
