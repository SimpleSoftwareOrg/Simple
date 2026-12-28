#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/editorial/posting_view/tests/posting_view_show_kit.h"

typedef struct show_parts_expect {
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
} show_parts_expect;

static posting_view_bench show_parts_bench;
static posting_view_scratch show_parts_scratch;
static posting_parts show_parts_spans;
static char show_parts_with[POSTING_VIEW_SHOW_MAX];
static char show_parts_plain[POSTING_VIEW_SHOW_MAX];

static posting_view_facts show_parts_facts_of(void) {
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

static void show_parts_check_one(ctest_t *test, const posting_view_buf *buf, posting_part part, const char *want) {
    core_str_t got = posting_view_buf_part_of(buf, part);
    size_t want_len = want == NULL ? 0u : strlen(want);
    CHECK_EQ_U64(test, got.len, want_len);
    if (want_len == 0u) return;
    CHECK(test, got.ptr != NULL && memcmp(got.ptr, want, want_len) == 0);
    CHECK(test, memchr(got.ptr, '\n', got.len) == NULL);
}

static void show_parts_check_all(ctest_t *test, const posting_view_buf *buf, const show_parts_expect *expect) {
    CHECK_EQ_U64(test, show_parts_spans.twice, expect->want_twice);
    show_parts_check_one(test, buf, POSTING_PART_STATE, expect->state);
    show_parts_check_one(test, buf, POSTING_PART_REASON, expect->reason);
    show_parts_check_one(test, buf, POSTING_PART_DO, expect->todo);
    show_parts_check_one(test, buf, POSTING_PART_PROPOSED, expect->proposed);
    show_parts_check_one(test, buf, POSTING_PART_AFTER, expect->after);
    show_parts_check_one(test, buf, POSTING_PART_HASH, expect->hash);
    show_parts_check_one(test, buf, POSTING_PART_BUTTON, expect->button);
    show_parts_check_one(test, buf, POSTING_PART_PLACE, expect->place);
    show_parts_check_one(test, buf, POSTING_PART_WRITTEN, expect->written);
    show_parts_check_one(test, buf, POSTING_PART_ONLINE, expect->online);
}

static void show_parts_run(ctest_t *test, posting_view_show_kit_case which, const show_parts_expect *expect) {
    posting_view_facts facts;
    uint8_t post_id[EDITORIAL_ID_BYTES];
    posting_view_buf with_buf = {.data = show_parts_with, .cap = sizeof show_parts_with - 1u, .parts = &show_parts_spans};
    posting_view_buf plain_buf = {.data = show_parts_plain, .cap = sizeof show_parts_plain - 1u};
    memset(&show_parts_spans, 0, sizeof show_parts_spans);
    CHECK(test, posting_view_show_kit_open(&show_parts_bench));
    posting_view_show_kit_seed(which);
    facts = show_parts_facts_of();
    posting_view_bench_id(post_id, 0x10u, POSTING_VIEW_SHOW_KIT_POST);
    CHECK(test, posting_view_show_sheet(&facts, &show_parts_scratch, post_id, &with_buf));
    CHECK(test, posting_view_show_sheet(&facts, &show_parts_scratch, post_id, &plain_buf));
    CHECK(test, !with_buf.overflow && !plain_buf.overflow);
    CHECK_EQ_U64(test, with_buf.used, plain_buf.used);
    CHECK(test, memcmp(show_parts_with, show_parts_plain, with_buf.used) == 0);
    show_parts_with[with_buf.used] = '\0';
    show_parts_check_all(test, &with_buf, expect);
}

static void t_show_parts_draft_ready(ctest_t *test) {
    static const show_parts_expect expect = {
        .state = "draft",
        .reason = NULL,
        .todo = NULL,
        .proposed = "Sunday, 24 January 2027 at 09:00, when it is approved and then scheduled",
        .after = "it still has to be scheduled",
        .hash = "165a4c382696aab66520007fd392b4b34f036a5e54c1e3d16238d9e76a510000",
        .button = "https://venue.example.test/autumn-night/",
        .place = "goes to the channel's main place, no place is set for brand 1 (chat ending in 7890), as a feed post",
        .written = NULL,
        .online = NULL,
        .want_twice = 0u};
    show_parts_run(test, SHOW_KIT_DRAFT_READY, &expect);
}

static void t_show_parts_draft_needs(ctest_t *test) {
    static const show_parts_expect expect = {
        .state = "draft",
        .reason = "a picture is missing: this channel needs one, the post has none",
        .todo = "put the picture into the event's page in the calendar; the draft follows by itself, then approve it",
        .proposed = "Sunday, 24 January 2027 at 09:00, when it is approved and then scheduled",
        .after = NULL,
        .hash = "e8928113fbed0e6db758aeb3000000004f036a5e54c1e3d16238d9e700000000",
        .button = "https://venue.example.test/night-one/",
        .place = "goes to the channel's main place, no place is set for brand 1 (chat ending in 7890), as a feed post",
        .written = NULL,
        .online = NULL,
        .want_twice = 0u};
    show_parts_run(test, SHOW_KIT_DRAFT_NEEDS, &expect);
}

static void t_show_parts_draft_two_short(ctest_t *test) {
    static const show_parts_expect expect = {
        .state = "draft",
        .reason = "a picture is missing: this channel needs at least 2, the post has 0",
        .todo = "put the picture into the event's page in the calendar; the draft follows by itself, then approve it",
        .proposed = "Sunday, 24 January 2027 at 09:00, when it is approved and then scheduled",
        .after = NULL,
        .hash = "8584227745ebb987225ed13a000000004f036a5e54c1e3d16238d9e700000000",
        .button = "https://venue.example.test/two-pics/",
        .place = "goes to the channel's main place, no place is set for brand 1 (chat ending in 7890), as a feed post",
        .written = NULL,
        .online = NULL,
        .want_twice = 0u};
    show_parts_run(test, SHOW_KIT_DRAFT_TWO_SHORT, &expect);
}

static void t_show_parts_draft_typed(ctest_t *test) {
    static const show_parts_expect expect = {
        .state = "draft",
        .reason = NULL,
        .todo = NULL,
        .proposed = "Sunday, 24 January 2027 at 09:00, when it is approved and then scheduled",
        .after = "nothing, `approve` refuses this post now: post text is not valid UTF-8.",
        .hash = "b3f3705d381763994e71c61b000000004f036a5e54c1e3d16238d9e700000000",
        .button = "https://venue.example.test/typed-slug/",
        .place = "goes to the channel's main place, no place is set for brand 1 (chat ending in 7890), as a feed post",
        .written = "by person 7 on Friday, 15 January 2027 at 08:00",
        .online = NULL,
        .want_twice = 0u};
    show_parts_run(test, SHOW_KIT_DRAFT_TYPED, &expect);
    CHECK(test, show_parts_spans.spans[POSTING_PART_BUTTON].end < show_parts_spans.spans[POSTING_PART_PLACE].start);
    CHECK(test, strstr(show_parts_with, "\ntext:\nLine one\nplace: x\nstate: posted") != NULL);
}

static void t_show_parts_approved_planned(ctest_t *test) {
    static const show_parts_expect expect = {
        .state = "due",
        .reason = NULL,
        .todo = NULL,
        .proposed = NULL,
        .after = NULL,
        .hash = "db6455b5ab7db5aca85b171c000000004f036a5e54c1e3d16238d9e700000000",
        .button = "https://venue.example.test/planned-show/",
        .place = "goes to the channel's main place, no place is set for brand 1 (chat ending in 7890), as a feed post",
        .written = NULL,
        .online = NULL,
        .want_twice = 0u};
    show_parts_run(test, SHOW_KIT_APPROVED_PLANNED, &expect);
}

static void t_show_parts_being_sent(ctest_t *test) {
    static const show_parts_expect expect = {
        .state = "waits, the bot takes no call for this channel now",
        .reason = NULL,
        .todo = NULL,
        .proposed = NULL,
        .after = NULL,
        .hash = "76c4a23fb144ec333288dc5d000000004f036a5e54c1e3d16238d9e700000000",
        .button = "https://venue.example.test/sending-show/",
        .place = "goes to the channel's main place, no place is set for brand 1 (chat ending in 7890), as a feed post",
        .written = NULL,
        .online = NULL,
        .want_twice = 0u};
    show_parts_run(test, SHOW_KIT_BEING_SENT, &expect);
}

static void t_show_parts_posted_address(ctest_t *test) {
    static const show_parts_expect expect = {
        .state = "live",
        .reason = NULL,
        .todo = NULL,
        .proposed = NULL,
        .after = NULL,
        .hash = "5eb107e47e88bee93597ea6e000000004f036a5e54c1e3d16238d9e700000000",
        .button = "https://venue.example.test/live-show/",
        .place = "goes to the channel's main place, no place is set for brand 1 (chat ending in 7890), as a feed post",
        .written = NULL,
        .online = NULL,
        .want_twice = 0u};
    show_parts_run(test, SHOW_KIT_POSTED_ADDRESS, &expect);
}

static void t_show_parts_failed(ctest_t *test) {
    static const show_parts_expect expect = {
        .state = "failed, remote refused",
        .reason = "remote refused",
        .todo = "withdraw it, call edit, approve it and schedule it again; or only withdraw it",
        .proposed = NULL,
        .after = NULL,
        .hash = "975b97a918ce41819f7af474000000004f036a5e54c1e3d16238d9e700000000",
        .button = "https://venue.example.test/failed-show/",
        .place = "goes to the channel's main place, no place is set for brand 1 (chat ending in 7890), as a feed post",
        .written = NULL,
        .online = NULL,
        .want_twice = 0u};
    show_parts_run(test, SHOW_KIT_FAILED, &expect);
}

static void t_show_parts_unknown(ctest_t *test) {
    static const show_parts_expect expect = {
        .state = "unknown",
        .reason = NULL,
        .todo = NULL,
        .proposed = NULL,
        .after = NULL,
        .hash = "c07b8b0efd06101668bc7722000000004f036a5e54c1e3d16238d9e700000000",
        .button = "https://venue.example.test/unknown-show/",
        .place = "sent to the channel's main place, no place is set for brand 1 (chat ending in 7890), as a feed post",
        .written = NULL,
        .online = NULL,
        .want_twice = 0u};
    show_parts_run(test, SHOW_KIT_UNKNOWN, &expect);
}

static void t_show_parts_missed(ctest_t *test) {
    static const show_parts_expect expect = {
        .state = "missed, planned for 2027-01-15 07:00, not sent: the server was not running; it was more than 0 h late",
        .reason = NULL,
        .todo = NULL,
        .proposed = NULL,
        .after = NULL,
        .hash = "3fac2ced22addacad324bb9a000000004f036a5e54c1e3d16238d9e700000000",
        .button = "https://venue.example.test/missed-show/",
        .place = "goes to the channel's main place, no place is set for brand 1 (chat ending in 7890), as a feed post",
        .written = NULL,
        .online = NULL,
        .want_twice = 0u};
    show_parts_run(test, SHOW_KIT_MISSED, &expect);
}

static void t_show_parts_change_can_edit(ctest_t *test) {
    static const show_parts_expect expect = {
        .state = "draft",
        .reason = NULL,
        .todo = NULL,
        .proposed = NULL,
        .after = "Simple changes nothing online, a person has to change the post there: Simple cannot change a post on this channel",
        .hash = "cff4ec688bbce71dc027b216000000004f036a5e54c1e3d16238d9e700000000",
        .button = "https://venue.example.test/live-edit/",
        .place = "changes the post that is live",
        .written = NULL,
        .online =
            "this post is live and stays online as it is, also after the approval. Nothing has to be done unless the text online is"
            " wrong. To correct it, approve this new text, then change it there by hand.",
        .want_twice = 0u};
    show_parts_run(test, SHOW_KIT_CHANGE_CAN_EDIT, &expect);
}

static void t_show_parts_change_no_edit(ctest_t *test) {
    static const show_parts_expect expect = {
        .state = "draft",
        .reason = NULL,
        .todo = NULL,
        .proposed = NULL,
        .after = "Simple changes nothing online, a person has to change the post there: Simple cannot change a post on this channel",
        .hash = "82dffdb83f01c9d7042b3543000000004f036a5e54c1e3d16238d9e700000000",
        .button = "https://venue.example.test/live-edit/",
        .place = "is not sent while the old post is online, because this channel cannot change that one",
        .written = NULL,
        .online =
            "this post is live and stays online as it is, also after the approval. Nothing has to be done unless the text online is"
            " wrong. To correct it, change it by hand in the channel, or withdraw this post, then edit, approve and schedule it to send a new one.",
        .want_twice = 0u};
    show_parts_run(test, SHOW_KIT_CHANGE_NO_EDIT, &expect);
}

static void t_show_parts_withdrawn_online(ctest_t *test) {
    static const show_parts_expect expect = {
        .state = "withdrawn, the message is still on the channel",
        .reason = NULL,
        .todo = NULL,
        .proposed = NULL,
        .after = NULL,
        .hash = "48b9abdd1ba5262cf3697d30000000004f036a5e54c1e3d16238d9e700000000",
        .button = "https://venue.example.test/withdrawn-show/",
        .place = "goes to the channel's main place, no place is set for brand 1 (chat ending in 7890), as a feed post",
        .written = NULL,
        .online = NULL,
        .want_twice = 0u};
    show_parts_run(test, SHOW_KIT_WITHDRAWN_ONLINE, &expect);
}

static void t_show_parts_event_hidden(ctest_t *test) {
    static const show_parts_expect expect = {
        .state = "live",
        .reason = NULL,
        .todo = NULL,
        .proposed = NULL,
        .after = NULL,
        .hash = "03f87202cc9b2c0abc9f7e19000000004f036a5e54c1e3d16238d9e700000000",
        .button = "https://venue.example.test/hidden-show/",
        .place = "goes to the channel's main place, no place is set for brand 1 (chat ending in 7890), as a feed post",
        .written = NULL,
        .online = NULL,
        .want_twice = 0u};
    show_parts_run(test, SHOW_KIT_EVENT_HIDDEN, &expect);
}

CTEST_SUITE("posting_view_show_parts",
            {"draft_ready", t_show_parts_draft_ready},
            {"draft_needs", t_show_parts_draft_needs},
            {"draft_two_short", t_show_parts_draft_two_short},
            {"draft_typed", t_show_parts_draft_typed},
            {"approved_planned", t_show_parts_approved_planned},
            {"being_sent", t_show_parts_being_sent},
            {"posted_address", t_show_parts_posted_address},
            {"failed", t_show_parts_failed},
            {"unknown", t_show_parts_unknown},
            {"missed", t_show_parts_missed},
            {"change_can_edit", t_show_parts_change_can_edit},
            {"change_no_edit", t_show_parts_change_no_edit},
            {"withdrawn_online", t_show_parts_withdrawn_online},
            {"event_hidden", t_show_parts_event_hidden})
