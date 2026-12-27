#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/editorial/posting_view/tests/posting_view_show_kit.h"

typedef struct show_parts_more_expect {
    const char *state;
    const char *reason;
    const char *todo;
    const char *proposed;
    const char *after;
    const char *hash;
    const char *button;
    const char *place;
    const char *written;
    const char *online;
    uint32_t want_twice;
    uint32_t reserved;
} show_parts_more_expect;

static posting_view_bench show_parts_more_bench;
static posting_view_scratch show_parts_more_scratch;
static posting_parts show_parts_more_spans;
static char show_parts_more_with[POSTING_VIEW_SHOW_MAX];
static char show_parts_more_plain[POSTING_VIEW_SHOW_MAX];

static posting_view_facts show_parts_more_facts_of(void) {
    return (posting_view_facts){.posts = posting_view_bench_posts(),
                                .pubs = posting_view_bench_pubs(),
                                .drafting = posting_view_bench_drafting(),
                                .alerts = posting_view_bench_alerts(),
                                .marks = posting_view_bench_marks(),
                                .content = posting_view_bench_content(),
                                .follow = posting_view_bench_follow(),
                                .rules = posting_view_bench_rules(),
                                .week_batch = posting_view_bench_week_batch(),
                                .now_utc = POSTING_VIEW_SHOW_KIT_NOW};
}

static void show_parts_more_check_one(ctest_t *test, const posting_view_buf *buf, posting_part part, const char *want) {
    core_str_t got = posting_view_buf_part_of(buf, part);
    size_t want_len = want == NULL ? 0u : strlen(want);
    CHECK_EQ_U64(test, got.len, want_len);
    if (want_len == 0u) return;
    CHECK(test, got.ptr != NULL && memcmp(got.ptr, want, want_len) == 0);
    CHECK(test, memchr(got.ptr, '\n', got.len) == NULL);
}

static void show_parts_more_check_all(ctest_t *test, const posting_view_buf *buf, const show_parts_more_expect *expect) {
    CHECK_EQ_U64(test, show_parts_more_spans.twice, expect->want_twice);
    show_parts_more_check_one(test, buf, POSTING_PART_STATE, expect->state);
    show_parts_more_check_one(test, buf, POSTING_PART_REASON, expect->reason);
    show_parts_more_check_one(test, buf, POSTING_PART_DO, expect->todo);
    show_parts_more_check_one(test, buf, POSTING_PART_PROPOSED, expect->proposed);
    show_parts_more_check_one(test, buf, POSTING_PART_AFTER, expect->after);
    show_parts_more_check_one(test, buf, POSTING_PART_HASH, expect->hash);
    show_parts_more_check_one(test, buf, POSTING_PART_BUTTON, expect->button);
    show_parts_more_check_one(test, buf, POSTING_PART_PLACE, expect->place);
    show_parts_more_check_one(test, buf, POSTING_PART_WRITTEN, expect->written);
    show_parts_more_check_one(test, buf, POSTING_PART_ONLINE, expect->online);
}

static void show_parts_more_run(ctest_t *test, posting_view_show_kit_case which, const show_parts_more_expect *expect) {
    posting_view_facts facts;
    uint8_t post_id[EDITORIAL_ID_BYTES];
    posting_view_buf with_buf = {.data = show_parts_more_with, .cap = sizeof show_parts_more_with - 1u, .parts = &show_parts_more_spans};
    posting_view_buf plain_buf = {.data = show_parts_more_plain, .cap = sizeof show_parts_more_plain - 1u};
    memset(&show_parts_more_spans, 0, sizeof show_parts_more_spans);
    CHECK(test, posting_view_show_kit_open(&show_parts_more_bench));
    posting_view_show_kit_seed(which);
    facts = show_parts_more_facts_of();
    posting_view_bench_id(post_id, 0x10u, POSTING_VIEW_SHOW_KIT_POST);
    CHECK(test, posting_view_show_sheet(&facts, &show_parts_more_scratch, post_id, &with_buf));
    CHECK(test, posting_view_show_sheet(&facts, &show_parts_more_scratch, post_id, &plain_buf));
    CHECK(test, !with_buf.overflow && !plain_buf.overflow);
    CHECK_EQ_U64(test, with_buf.used, plain_buf.used);
    CHECK(test, memcmp(show_parts_more_with, show_parts_more_plain, with_buf.used) == 0);
    show_parts_more_with[with_buf.used] = '\0';
    show_parts_more_check_all(test, &with_buf, expect);
}

static void t_show_parts_more_event_removed(ctest_t *test) {
    static const show_parts_more_expect expect = {
        .state = "withdrawn",
        .reason = NULL,
        .todo = NULL,
        .proposed = NULL,
        .after = NULL,
        .hash = "4d5b36c62ce1b20c9e0cd08a000000004f036a5e54c1e3d16238d9e700000000",
        .button = "none (the event has no page name)",
        .place = "goes to the channel's main place, no place is set for brand 1 (chat ending in 7890), as a feed post",
        .written = NULL,
        .online = NULL,
        .want_twice = 0u};
    show_parts_more_run(test, SHOW_KIT_EVENT_REMOVED, &expect);
}

static void t_show_parts_more_rejected(ctest_t *test) {
    static const show_parts_more_expect expect = {
        .state = "rejected",
        .reason = NULL,
        .todo = NULL,
        .proposed = NULL,
        .after = NULL,
        .hash = "e61e6fe275871db787c50881000000004f036a5e54c1e3d16238d9e700000000",
        .button = "https://venue.example.test/rejected-show/",
        .place = "goes to the channel's main place, no place is set for brand 1 (chat ending in 7890), as a feed post",
        .written = NULL,
        .online = NULL,
        .want_twice = 0u};
    show_parts_more_run(test, SHOW_KIT_REJECTED, &expect);
}

static void t_show_parts_more_no_destination(ctest_t *test) {
    static const show_parts_more_expect expect = {
        .state = "draft",
        .reason = NULL,
        .todo = NULL,
        .proposed = "Sunday, 24 January 2027 at 09:00, when it is approved and then scheduled",
        .after =
            "nothing goes out while no place is set for this post, `route_ids_set` sets one; when that is done in time, it "
            "still has to be scheduled",
        .hash = "b90b1bdf8235acb434ed1317d392b4b38b27ed526cfa29f9a2a2490e6a510000",
        .button = "none",
        .place = "goes to nowhere yet, no place is set for this channel, as a feed post",
        .written = NULL,
        .online = NULL,
        .want_twice = 0u};
    show_parts_more_run(test, SHOW_KIT_NO_DESTINATION, &expect);
}

static void t_show_parts_more_channel_stopped(ctest_t *test) {
    static const show_parts_more_expect expect = {
        .state = "waiting, the channel is stopped: the key is wrong or has expired",
        .reason = NULL,
        .todo = NULL,
        .proposed = NULL,
        .after = NULL,
        .hash = "bfffab2cd1b1cf570b857399000000004f036a5e54c1e3d16238d9e700000000",
        .button = "https://venue.example.test/stopped-show/",
        .place = "goes to the channel's main place, no place is set for brand 1 (chat ending in 7890), as a feed post",
        .written = NULL,
        .online = NULL,
        .want_twice = 0u};
    show_parts_more_run(test, SHOW_KIT_CHANNEL_STOPPED, &expect);
}

static void t_show_parts_more_channel_off(ctest_t *test) {
    static const show_parts_more_expect expect = {
        .state = "waits, the channel is switched off",
        .reason = NULL,
        .todo = NULL,
        .proposed = NULL,
        .after = NULL,
        .hash = "04ee653b4728d0c565259957000000004f036a5e54c1e3d16238d9e700000000",
        .button = "https://venue.example.test/off-show/",
        .place = "goes to the channel's main place, no place is set for brand 1 (chat ending in 7890), as a feed post",
        .written = NULL,
        .online = NULL,
        .want_twice = 0u};
    show_parts_more_run(test, SHOW_KIT_CHANNEL_OFF, &expect);
}

static void t_show_parts_more_channel_manual(ctest_t *test) {
    static const show_parts_more_expect expect = {
        .state = "draft",
        .reason = NULL,
        .todo = NULL,
        .proposed = "Sunday, 24 January 2027 at 09:00, when it is approved and then scheduled",
        .after = "it still has to be scheduled",
        .hash = "1422cddb74a78020a45066f0d392b4b34f036a5e54c1e3d16238d9e76a510000",
        .button = "https://venue.example.test/manual-show/",
        .place = "goes to the channel's main place, no place is set for brand 1 (chat ending in 7890), as a feed post",
        .written = NULL,
        .online = NULL,
        .want_twice = 0u};
    show_parts_more_run(test, SHOW_KIT_CHANNEL_MANUAL, &expect);
}

static void t_show_parts_more_no_text(ctest_t *test) {
    static const show_parts_more_expect expect = {
        .state = "draft",
        .reason = "it has no text yet",
        .todo = "write its text with edit, then approve it",
        .proposed = "Sunday, 24 January 2027 at 09:00, when it is approved and then scheduled",
        .after = NULL,
        .hash = "1e79805275a82bbc18086572000000004f036a5e54c1e3d16238d9e700000000",
        .button = "https://venue.example.test/empty-show/",
        .place = "goes to the channel's main place, no place is set for brand 1 (chat ending in 7890), as a feed post",
        .written = NULL,
        .online = NULL,
        .want_twice = 0u};
    show_parts_more_run(test, SHOW_KIT_NO_TEXT, &expect);
}

static void t_show_parts_more_four_pictures_one_bad(ctest_t *test) {
    static const show_parts_more_expect expect = {
        .state = "draft",
        .reason = NULL,
        .todo = NULL,
        .proposed = "Sunday, 24 January 2027 at 09:00, when it is approved and then scheduled",
        .after = NULL,
        .hash = "ec75b1d2bd45bb54d98217ab000000004f036a5e54c1e3d16238d9e700000000",
        .button = "https://venue.example.test/four-pics/",
        .place = "goes to the channel's main place, no place is set for brand 1 (chat ending in 7890), as a feed post",
        .written = NULL,
        .online = NULL,
        .want_twice = 0u};
    show_parts_more_run(test, SHOW_KIT_FOUR_PICTURES_ONE_BAD, &expect);
}

static void t_show_parts_more_pubs_17(ctest_t *test) {
    static const show_parts_more_expect expect = {
        .state = "scheduled",
        .reason = NULL,
        .todo = NULL,
        .proposed = NULL,
        .after = NULL,
        .hash = "d86c3f4362df3ab8524bd4b6000000004f036a5e54c1e3d16238d9e700000000",
        .button = "https://venue.example.test/many-pubs/",
        .place = "goes to the channel's main place, no place is set for brand 1 (chat ending in 7890), as a feed post",
        .written = NULL,
        .online = NULL,
        .want_twice = 0u};
    show_parts_more_run(test, SHOW_KIT_PUBS_17, &expect);
}

static void t_show_parts_more_taken_down_twice(ctest_t *test) {
    static const show_parts_more_expect expect = {
        .state = "draft",
        .reason = NULL,
        .todo = NULL,
        .proposed = NULL,
        .after = "Simple changes nothing online, a person has to change the post there: Simple cannot change a post on this channel",
        .hash = "9afdd324b05eac9734082879000000004f036a5e54c1e3d16238d9e700000000",
        .button = "https://venue.example.test/again-show/",
        .place = "changes the post that is live",
        .written = NULL,
        .online =
            "this post is live and stays online as it is, also after the approval. Nothing has to be done unless the text online is"
            " wrong. To correct it, approve this new text, then change it there by hand.",
        .want_twice = 16384u};
    show_parts_more_run(test, SHOW_KIT_TAKEN_DOWN_TWICE, &expect);
}

static void t_show_parts_more_live_and_hidden(ctest_t *test) {
    static const char want[] = "the event is hidden in the calendar, but this post is still online."
                               " To take it down, delete it there by hand, then call withdraw and do what its answer says.";
    posting_view_facts facts;
    uint8_t post_id[EDITORIAL_ID_BYTES];
    posting_view_buf sheet = {.data = show_parts_more_with, .cap = sizeof show_parts_more_with - 1u, .parts = &show_parts_more_spans};
    core_str_t online;
    memset(&show_parts_more_spans, 0, sizeof show_parts_more_spans);
    CHECK(test, posting_view_show_kit_open(&show_parts_more_bench));
    posting_view_show_kit_seed(SHOW_KIT_CHANGE_NO_EDIT);
    posting_view_bench_content()->events[0].status = 0u;
    facts = show_parts_more_facts_of();
    posting_view_bench_id(post_id, 0x10u, POSTING_VIEW_SHOW_KIT_POST);
    CHECK(test, posting_view_show_sheet(&facts, &show_parts_more_scratch, post_id, &sheet));
    online = posting_view_buf_part_of(&sheet, POSTING_PART_ONLINE);
    CHECK_EQ_MEM(test, online.ptr, online.len, want, sizeof want - 1u);
}

static void t_show_parts_more_cyrillic_8192(ctest_t *test) {
    posting_view_facts facts;
    uint8_t post_id[EDITORIAL_ID_BYTES];
    posting_view_buf with_buf = {.data = show_parts_more_with, .cap = sizeof show_parts_more_with - 1u, .parts = &show_parts_more_spans};
    posting_view_buf plain_buf = {.data = show_parts_more_plain, .cap = sizeof show_parts_more_plain - 1u};
    memset(&show_parts_more_spans, 0, sizeof show_parts_more_spans);
    CHECK(test, posting_view_show_kit_open(&show_parts_more_bench));
    posting_view_show_kit_seed(SHOW_KIT_CYRILLIC_8192);
    facts = show_parts_more_facts_of();
    posting_view_bench_id(post_id, 0x10u, POSTING_VIEW_SHOW_KIT_POST);
    CHECK(test, posting_view_show_sheet(&facts, &show_parts_more_scratch, post_id, &with_buf));
    CHECK(test, posting_view_show_sheet(&facts, &show_parts_more_scratch, post_id, &plain_buf));
    CHECK_EQ_U64(test, with_buf.used, plain_buf.used);
    CHECK(test, memcmp(show_parts_more_with, show_parts_more_plain, with_buf.used) == 0);
    show_parts_more_check_one(test, &with_buf, POSTING_PART_STATE, "draft");
    CHECK_EQ_U64(test, posting_view_buf_part_of(&with_buf, POSTING_PART_HASH).len, 64u);
    CHECK_EQ_U64(test, show_parts_more_spans.twice, 0u);
}

static void t_show_parts_more_unknown_id(ctest_t *test) {
    posting_view_facts facts;
    uint8_t post_id[EDITORIAL_ID_BYTES];
    posting_view_buf with_buf = {.data = show_parts_more_with, .cap = sizeof show_parts_more_with - 1u, .parts = &show_parts_more_spans};
    CHECK(test, posting_view_show_kit_open(&show_parts_more_bench));
    facts = show_parts_more_facts_of();
    posting_view_bench_id(post_id, 0x10u, 99u);
    CHECK(test, !posting_view_show_sheet(&facts, &show_parts_more_scratch, post_id, &with_buf));
}

CTEST_SUITE("posting_view_show_parts_more",
            {"event_removed", t_show_parts_more_event_removed},
            {"rejected", t_show_parts_more_rejected},
            {"no_destination", t_show_parts_more_no_destination},
            {"channel_stopped", t_show_parts_more_channel_stopped},
            {"channel_off", t_show_parts_more_channel_off},
            {"channel_manual", t_show_parts_more_channel_manual},
            {"no_text", t_show_parts_more_no_text},
            {"four_pictures_one_bad", t_show_parts_more_four_pictures_one_bad},
            {"pubs_17", t_show_parts_more_pubs_17},
            {"taken_down_twice", t_show_parts_more_taken_down_twice},
            {"live_and_hidden", t_show_parts_more_live_and_hidden},
            {"cyrillic_8192", t_show_parts_more_cyrillic_8192},
            {"unknown_id", t_show_parts_more_unknown_id})
