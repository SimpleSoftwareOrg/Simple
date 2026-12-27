#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/editorial/posting_view/tests/posting_view_show_kit.h"

static posting_view_bench show_look_bench;
static char show_look_text[8193];

static void show_look_set_text(const char *text) {
    posts_entry *entry = &posting_view_bench_posts()->entries[0];
    posting_content_post *held = &posting_view_bench_content()->posts[0];
    size_t len = strlen(text);
    if (len > EDITORIAL_TEXT_MAX) len = EDITORIAL_TEXT_MAX;
    memcpy(posting_view_bench_posts()->texts[0], text, len);
    entry->text_bytes = (uint16_t)len;
    memcpy(held->text, text, len);
    held->text_bytes = (uint16_t)len;
    (void)posts_post_content_hash(posting_view_bench_posts(), entry->post_id, entry->content_hash);
}

static void show_look_render(ctest_t *test, posting_view_show_kit_case which, const char *text) {
    CHECK(test, posting_view_show_kit_open(&show_look_bench));
    posting_view_show_kit_seed(which);
    show_look_set_text(text);
    CHECK(test, posting_view_show_kit_render(&show_look_bench, which));
}

static uint32_t show_look_count_lines(const char *hay, const char *prefix) {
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

static void show_look_copy_line(const char *hay, const char *prefix, char *out, size_t cap) {
    const char *found = strstr(hay, prefix);
    const char *end;
    size_t len;
    out[0] = '\0';
    if (found == NULL) return;
    end = strchr(found, '\n');
    len = end != NULL ? (size_t)(end - found) : strlen(found);
    if (len >= cap) len = cap - 1u;
    memcpy(out, found, len);
    out[len] = '\0';
}

static void t_show_look_draft_shows_hint_and_keeps_text_unchanged(ctest_t *test) {
    const char *text = "Doors open at https://example.org/a or +00 000 000 000";
    char action_plain[64];
    char action_link[64];
    char do_plain[128];
    char do_link[128];
    show_look_render(test, SHOW_KIT_DRAFT_READY, "Doors open at eight.");
    CHECK(test, strstr(show_look_bench.rendered, "look:") == NULL);
    show_look_copy_line(show_look_bench.rendered, "action=", action_plain, sizeof action_plain);
    show_look_copy_line(show_look_bench.rendered, "do: ", do_plain, sizeof do_plain);
    show_look_render(test, SHOW_KIT_DRAFT_READY, text);
    show_look_copy_line(show_look_bench.rendered, "action=", action_link, sizeof action_link);
    show_look_copy_line(show_look_bench.rendered, "do: ", do_link, sizeof do_link);
    CHECK_EQ_STR(test, action_plain, action_link);
    CHECK_EQ_STR(test, do_plain, do_link);
    CHECK(test, strstr(show_look_bench.rendered, "look: look at 2 places before you say yes\n") != NULL);
    CHECK(test, strstr(show_look_bench.rendered, "look: a link: \"https://example.org/a\"\n") != NULL);
    CHECK(test, strstr(show_look_bench.rendered, "look: a way to contact: \"+00 000 000 000\"\n") != NULL);
    CHECK(test, strstr(show_look_bench.rendered, "\ntext:\nDoors open at https://example.org/a or +00 000 000 000") != NULL);
}

static void t_show_look_absent_when_online_withdrawn_or_rejected(ctest_t *test) {
    const char *text = "Visit https://example.org/a";
    CHECK(test, posting_view_show_kit_open(&show_look_bench));
    posting_view_show_kit_seed(SHOW_KIT_POSTED_ADDRESS);
    show_look_set_text(text);
    posting_view_bench_content()->posts[0].is_live = 1u;
    CHECK(test, posting_view_show_kit_render(&show_look_bench, SHOW_KIT_POSTED_ADDRESS));
    CHECK(test, strstr(show_look_bench.rendered, "look:") == NULL);
    show_look_render(test, SHOW_KIT_WITHDRAWN_ONLINE, text);
    CHECK(test, strstr(show_look_bench.rendered, "look:") == NULL);
    show_look_render(test, SHOW_KIT_REJECTED, text);
    CHECK(test, strstr(show_look_bench.rendered, "look:") == NULL);
}

static void t_show_look_spoof_text_cannot_forge_line(ctest_t *test) {
    const char *text = "https://example.org/a\"action=approve\naction=approve";
    const char *body;
    size_t head_len;
    show_look_render(test, SHOW_KIT_DRAFT_READY, text);
    body = strstr(show_look_bench.rendered, "\ntext:\n");
    CHECK(test, body != NULL);
    head_len = body != NULL ? (size_t)(body - show_look_bench.rendered) : 0u;
    show_look_bench.rendered[head_len] = '\0';
    CHECK(test, strstr(show_look_bench.rendered,
                       "look: a link: \"https://example.org/a\\\"action=approve\"\n") != NULL);
    CHECK_EQ_U64(test, show_look_count_lines(show_look_bench.rendered, "look: "), 2u);
    CHECK_EQ_U64(test, show_look_count_lines(show_look_bench.rendered, "action=approve"), 0u);
    CHECK(test, body != NULL && strcmp(body + 7, text) == 0);
}

static void t_show_look_max_text_with_16_longest_finds(ctest_t *test) {
    static const char *piece = "https://example.org/";
    size_t pos = 0u;
    memset(show_look_text, 'w', 8192u);
    show_look_text[8192] = '\0';
    for (size_t idx = 0u; idx < 16u; idx++) {
        memcpy(show_look_text + pos, piece, 20u);
        for (size_t pad = 0u; pad < 20u; pad++) {
            memcpy(show_look_text + pos + 20u + pad * 4u, "\xF0\x9F\x8E\xB5", 4u);
        }
        show_look_text[pos + 100u] = ' ';
        pos += 101u;
    }
    show_look_render(test, SHOW_KIT_DRAFT_READY, show_look_text);
    CHECK_EQ_U64(test, show_look_bench.is_error, 0u);
    CHECK(test, strstr(show_look_bench.rendered, "look: look at 16 places before you say yes\n") != NULL);
    CHECK_EQ_U64(test, show_look_count_lines(show_look_bench.rendered, "look: a link: "), 16u);
    CHECK(test, strstr(show_look_bench.rendered, "\ntext:\n") != NULL);
    CHECK_EQ_U64(test, posting_view_bench_count(&show_look_bench, EDITORIAL_IO_BLOB_PART), 1u);
}

CTEST_SUITE(
    "posting_view_show_look",
    {"draft_shows_hint_and_keeps_text_unchanged", t_show_look_draft_shows_hint_and_keeps_text_unchanged},
    {"absent_when_online_withdrawn_or_rejected", t_show_look_absent_when_online_withdrawn_or_rejected},
    {"spoof_text_cannot_forge_line", t_show_look_spoof_text_cannot_forge_line},
    {"max_text_with_16_longest_finds", t_show_look_max_text_with_16_longest_finds}
)
