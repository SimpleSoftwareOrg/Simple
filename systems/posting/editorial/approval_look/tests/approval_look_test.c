#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/editorial/approval_look/approval_look.h"
#include "systems/posting/shared/posting_approval/posting_approval.h"

static posting_content_state look_content;
static text_look_out look_room;
static char look_buf_with[24576];
static char look_buf_plain[24576];
static char look_text_long[8192];
static const char *look_base;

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
    approval_look_show(&buf, &post, &(const approval_look_sheet){.text = text, .room = scratch});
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
        "look at 2 places before you say yes\n"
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

static void look_check_same_answer(ctest_t *test, const char *text) {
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
    end_with = strstr(look_buf_with, "button: ");
    end_plain = strstr(look_buf_plain, "button: ");
    CHECK(test, end_with != NULL && end_plain != NULL && strcmp(end_with, end_plain) == 0);
    CHECK(test, strstr(look_buf_plain, "look:") == NULL);
}

static void t_look_hint_keeps_sheet_hash_unchanged(ctest_t *test) {
    look_check_same_answer(test, "visit https://example.org/a");
    look_check_same_answer(test, "a \xE2\x80\x93 b \xD1\x82\xD0\xB5\xD0\xBB.0000000000 https://example.org/a");
    look_check_same_answer(test, "exam\xC2\xADple.org \xE2\x80\x93 email/some.one@example.org 0000000000/0000000000");
    CHECK(test, strstr(look_buf_with, "place") != NULL);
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
    CHECK_EQ_U64(test, look_count_prefix(look_buf_with, "look: "), 1u);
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
    CHECK(test, strstr(look_buf_with, "look at 17 places before you say yes\n") != NULL);
    CHECK_EQ_U64(test, look_count_prefix(look_buf_with, "look: a link: "), 16u);
    CHECK(test, strstr(look_buf_with, "look: and 1 more place\n") != NULL);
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
    approval_look_show(&full_buf, &post, &(const approval_look_sheet){.text = (core_str_t){look_text_long, sizeof look_text_long}, .room = &look_room});
    CHECK(test, !full_buf.overflow);
    CHECK_EQ_U64(test, look_count_prefix(look_buf_with, "look: a link: "), 16u);
    approval_look_show(&tight_buf, &post, &(const approval_look_sheet){.text = (core_str_t){look_text_long, sizeof look_text_long}, .room = &look_room});
    CHECK(test, !tight_buf.overflow);
    look_buf_plain[tight_buf.used] = '\0';
    CHECK(test, strstr(look_buf_plain, "look:") == NULL);
    CHECK(test, strstr(look_buf_plain, "button: ") != NULL);
}

static void look_check_lines(ctest_t *test, const char *text, const char *want) {
    const char *found;
    look_open_draft();
    look_content.has_image_base = look_base != NULL ? 1u : 0u;
    if (look_base != NULL) {
        look_content.image_base_bytes = (uint16_t)strlen(look_base);
        memcpy(look_content.image_base, look_base, strlen(look_base));
    }
    look_render(EDITORIAL_POST_DRAFT, core_str_from_cstr(text), look_buf_with, &look_room);
    found = strstr(look_buf_with, "look at ");
    CHECK(test, found != NULL && strncmp(found, want, strlen(want)) == 0);
}

static void t_look_links_and_contacts_before_dashes(ctest_t *test) {
    look_base = NULL;
    look_check_lines(test, "a \xE2\x80\x93 b 0000000000 c \xE2\x80\x93 d https://example.org/a",
                     "look at 4 places before you say yes\n"
                     "look: a way to contact: \"0000000000\"\n"
                     "look: a link: \"https://example.org/a\"\n"
                     "look: 2 long dashes, the first in \"a \xE2\x80\x93 b 0000000000\"\nbutton: ");
    look_check_lines(test, "a \xE2\x80\x93 b",
                     "look at 1 place before you say yes\nlook: a long dash in \"a \xE2\x80\x93 b\"\nbutton: ");
}

static void t_look_own_links_are_one_line(ctest_t *test) {
    look_base = "https://Example.org/img/";
    look_check_lines(test, "HTTPS://EXAMPLE.ORG/a example.org 0000000000 https://u@example.org:8443?x \xE2\x80\x93 z",
                     "look at 5 places before you say yes\n"
                     "look: a way to contact: \"0000000000\"\n"
                     "look: our own link stands in it\n"
                     "look: a long dash in ");
    look_base = NULL;
    look_check_lines(test, "example.org", "look at 1 place before you say yes\nlook: a link: \"example.org\"\n");
}

static void t_look_other_hosts_are_not_ours(ctest_t *test) {
    static const char *const others[] = {"not-example.org", "www.example.org", "example.org.example.net",
                                         "https://example.org@example.net/a", "https://example.net\\@example.org"};
    look_base = "https://example.org/";
    for (size_t index = 0u; index < sizeof others / sizeof others[0]; index++) {
        look_check_lines(test, others[index], "look at 1 place before you say yes\nlook: a link: \"");
    }
}

static void t_look_unseen_sign_in_a_host_is_said(ctest_t *test) {
    look_base = "https://ple.org/";
    look_check_lines(test, "see exam\xC2\xADple.org now",
                     "look at 1 place before you say yes\n"
                     "look: a link: \"example.org\" (an unseen sign in it)\n");
    look_check_lines(test, "see example.org\xE2\x80\x8B.example.net now",
                     "look at 1 place before you say yes\n"
                     "look: a link: \"example.org.example.net\" (an unseen sign in it)\n");
}

static size_t look_render_short(const char *text, size_t spare) {
    static const uint8_t post_id[EDITORIAL_ID_BYTES] = {7};
    approval_words_post post = {
        .content = &look_content, .post_id = post_id, .event_id = look_content.posts[0].event_id,
        .revision = 1, .channel = 1, .state = EDITORIAL_POST_DRAFT};
    posting_view_buf buf = {.data = look_buf_plain};
    const char *top;
    look_open_draft();
    look_render(EDITORIAL_POST_DRAFT, core_str_from_cstr(text), look_buf_with, &look_room);
    top = strstr(look_buf_with, "look at ");
    if (top == NULL) return 0u;
    buf.cap = (size_t)(top - look_buf_with) + strlen(text) + 4608u + spare;
    memset(look_buf_plain, 0, sizeof look_buf_plain);
    approval_look_show(&buf, &post, &(const approval_look_sheet){.text = core_str_from_cstr(text), .room = &look_room});
    return buf.used;
}

static void t_look_short_room_says_how_many_are_missing(ctest_t *test) {
    const char *text = "@abca @abcb @abcc @abcd @abce @abcf @abcg @abch @abci \xE2\x80\x93 z";
    CHECK(test, look_render_short(text, 200u) > 0u);
    CHECK(test, strstr(look_buf_plain, "look at 10 places before you say yes\n") != NULL);
    CHECK_EQ_U64(test, look_count_prefix(look_buf_plain, "look: a way to contact: "), 3u);
    CHECK(test, strstr(look_buf_plain, "look: and 7 more places\nbutton: ") != NULL);
    CHECK(test, strstr(look_buf_plain, "long dash") == NULL);
}

CTEST_SUITE(
    "approval_look",
    {"look_hint_follows_unseen_line", t_look_hint_follows_unseen_line},
    {"look_hint_keeps_sheet_hash_unchanged", t_look_hint_keeps_sheet_hash_unchanged},
    {"look_hint_absent_for_online_withdrawn_or_over", t_look_hint_absent_for_online_withdrawn_or_over},
    {"look_hint_neutralizes_spoofing", t_look_hint_neutralizes_spoofing},
    {"look_hint_17_finds_sums_17_shows_16", t_look_hint_17_finds_sums_17_shows_16},
    {"look_hint_largest_text_fits_and_tight_drops_hint", t_look_hint_largest_text_fits_and_tight_drops_hint},
    {"links_and_contacts_before_dashes", t_look_links_and_contacts_before_dashes},
    {"own_links_are_one_line", t_look_own_links_are_one_line},
    {"other_hosts_are_not_ours", t_look_other_hosts_are_not_ours},
    {"unseen_sign_in_a_host_is_said", t_look_unseen_sign_in_a_host_is_said},
    {"short_room_says_how_many_are_missing", t_look_short_room_says_how_many_are_missing}
)
