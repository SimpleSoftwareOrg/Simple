#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/channels/catalog/channels_catalog.h"
#include "systems/posting/editorial/posting_ask/tests/posting_ask_bench.h"

enum { ASK_LIVE_EVENT_S = 216000 };

static const char ASK_LIVE_POST[] = "{\"post_id\":\"10000000000000000000000000000001\"%s}";
static const char ASK_LIVE_TEXT[] = ",\"text\":\"Better\"";

static posting_ask_bench ask_live_bench;
static char ask_live_args[400];
static char ask_live_words[4097];

static void ask_live_channel(uint16_t flags) {
    posting_content_channel *slot = &posting_ask_bench_content()->channels[0];
    slot->has_desc = 1u;
    slot->desc = (editorial_channel_desc){.channel = 1u, .service = CHANNELS_SERVICE_BOT, .mode = EDITORIAL_MODE_API, .flags = flags};
}

static void ask_live_setup(ctest_t *test, bool is_online, uint8_t state) {
    const posting_ask_bench_post_spec spec = {.num = 1u, .channel = 1u, .text = "Blue Party",
                                              .start_utc = POSTING_ASK_BENCH_START_UTC + ASK_LIVE_EVENT_S};
    const posting_ask_bench_pub_spec pub = {.due_utc = POSTING_ASK_BENCH_START_UTC - 600, .num = 1u, .post = 1u, .revision = 1u, .channel = 1u,
                                            .state = EDITORIAL_PUB_LIVE_STATE, .mode = EDITORIAL_MODE_API, .remote_id = "42"};
    CHECK(test, posting_ask_bench_open(&ask_live_bench));
    CHECK_EQ_I64(test, posting_ask_bench_set_editor(&ask_live_bench, 5, 2), EVTEST_OK);
    CHECK_EQ_I64(test, posting_ask_bench_set_approver(&ask_live_bench, 5, 1), EVTEST_OK);
    CHECK(test, posting_ask_bench_seed_post(&spec, NULL) && posting_ask_bench_mark_approved(0u));
    if (is_online) CHECK(test, posting_ask_bench_seed_pub(&pub));
    posting_ask_bench_content()->posts[0].is_live = is_online ? 1u : 0u;
    if (is_online) posting_ask_bench_content()->pubs[0].order = posting_ask_bench_content()->posts[0].place_order + 1u;
    posting_ask_bench_posts()->entries[0].state = state;
    ask_live_channel(EDITORIAL_CHAN_CAN_EDIT | EDITORIAL_CHAN_CAN_DELETE);
}

static uint8_t ask_live_ask(ctest_t *test, uint8_t tool, const char *more) {
    const posting_ask_bench_call call = {.tool = tool, .caller = CALL_CALLER_PERSON, .person = 5u, .args = ask_live_args};
    editorial_posting_answered answer = {0};
    (void)snprintf(ask_live_args, sizeof ask_live_args, ASK_LIVE_POST, more);
    CHECK_EQ_I64(test, posting_ask_bench_ask(&ask_live_bench, &call), EVTEST_OK);
    CHECK(test, posting_ask_bench_answer(&ask_live_bench, &answer));
    CHECK(test, posting_ask_bench_words(&ask_live_bench, ask_live_words, sizeof ask_live_words));
    return answer.outcome == POSTING_OUTCOME_OK ? 0u : answer.reason;
}

static uint8_t ask_live_edit(ctest_t *test, const char *more) {
    return ask_live_ask(test, POSTING_TOOL_EDIT, more);
}

static uint32_t ask_live_place_of(uint16_t kind) {
    const uint32_t count = evtest_output_count(&ask_live_bench.kit.bench);
    for (uint32_t index = 0; index < count; index++) {
        ev_head head;
        const unsigned char *payload = NULL;
        if (evtest_output(&ask_live_bench.kit.bench, index, &head, &payload) && head.kind == kind) return index;
    }
    return count;
}

static void t_ask_live_the_approval_ends_before_the_new_draft(ctest_t *test) {
    static const uint8_t STATES[] = {EDITORIAL_POST_APPROVED_STATE, EDITORIAL_POST_SCHEDULED_STATE};
    for (size_t index = 0; index < sizeof STATES; index++) {
        editorial_post_stale stale = {0};
        ask_live_setup(test, true, STATES[index]);
        CHECK_EQ_U64(test, ask_live_edit(test, ASK_LIVE_TEXT), 0);
        CHECK_EQ_U64(test, posting_ask_bench_count(&ask_live_bench, EDITORIAL_POST_STALE), 1);
        CHECK_EQ_U64(test, posting_ask_bench_count(&ask_live_bench, EDITORIAL_EDIT_WANTED), 1);
        CHECK(test, ask_live_place_of(EDITORIAL_POST_STALE) < ask_live_place_of(EDITORIAL_EDIT_WANTED));
        CHECK(test, posting_ask_bench_payload(&ask_live_bench, EDITORIAL_POST_STALE, &stale, sizeof stale));
        CHECK_EQ_U64(test, stale.reason, EDITORIAL_STALE_PERSON_EDITS);
        CHECK_EQ_U64(test, stale.revision, 1);
        CHECK(test, stale.cause_event_seq != 0u);
    }
}

static void t_ask_live_an_open_draft_only_gets_the_next_text(ctest_t *test) {
    static const uint8_t STATES[] = {EDITORIAL_POST_DRAFT, EDITORIAL_POST_STALE_STATE, EDITORIAL_POST_REJECTED_STATE};
    for (size_t index = 0; index < sizeof STATES; index++) {
        ask_live_setup(test, true, STATES[index]);
        CHECK_EQ_U64(test, ask_live_edit(test, ASK_LIVE_TEXT), 0);
        CHECK_EQ_U64(test, posting_ask_bench_count(&ask_live_bench, EDITORIAL_POST_STALE), 0);
        CHECK_EQ_U64(test, posting_ask_bench_count(&ask_live_bench, EDITORIAL_EDIT_WANTED), 1);
    }
}

static void ask_live_is_refused(ctest_t *test, const char *words) {
    CHECK_EQ_U64(test, ask_live_edit(test, ASK_LIVE_TEXT), POSTING_REASON_BAD_TRANSITION);
    CHECK(test, strstr(ask_live_words, words) != NULL);
    CHECK_EQ_U64(test, posting_ask_bench_count(&ask_live_bench, EDITORIAL_POST_STALE), 0);
    CHECK_EQ_U64(test, posting_ask_bench_count(&ask_live_bench, EDITORIAL_EDIT_WANTED), 0);
}

static void t_ask_live_a_planned_post_that_is_not_online_stays_refused(ctest_t *test) {
    ask_live_setup(test, false, EDITORIAL_POST_APPROVED_STATE);
    ask_live_is_refused(test, "this post is approved. To change it, call withdraw");
    ask_live_setup(test, false, EDITORIAL_POST_SCHEDULED_STATE);
    ask_live_is_refused(test, "this post is approved. To change it, call withdraw");
}

static void t_ask_live_a_channel_that_cannot_change_a_message_names_the_old_way(ctest_t *test) {
    ask_live_setup(test, true, EDITORIAL_POST_SCHEDULED_STATE);
    ask_live_channel(EDITORIAL_CHAN_CAN_DELETE);
    ask_live_is_refused(test, "call withdraw, which takes it down, then edit, approve and schedule: it goes out as a new post.");
    posting_ask_bench_content()->pubs[0].remote_id_bytes = 0u;
    ask_live_is_refused(test, "but the number of its message is not known, so Simple cannot change or delete it. Delete the message there by hand,");
}

static void ask_live_goes(void) {
    pub_marks_state *marks = posting_ask_bench_marks();
    marks->records[0] = (pub_marks_record){.gone_utc = 1, .channel = 1u, .used = 1u};
    memcpy(marks->records[0].pub_id, posting_ask_bench_pubs()->records[0].pub_id, EDITORIAL_ID_BYTES);
    for (size_t slot = 0; slot < PUB_MARKS_INDEX_SLOTS; slot++) marks->index[slot] = 1u;
    marks->count = 1u;
}

static void t_ask_live_a_message_that_is_gone_is_not_corrected(ctest_t *test) {
    ask_live_setup(test, true, EDITORIAL_POST_SCHEDULED_STATE);
    ask_live_goes();
    ask_live_is_refused(test, "a later look did not find this post on the channel");
}

static uint8_t ask_live_approve(ctest_t *test) {
    static posting_content_approval found;
    uint8_t shown[EDITORIAL_HASH_BYTES];
    char more[EDITORIAL_HASH_BYTES * 2 + 32];
    size_t used = (size_t)snprintf(more, sizeof more, ",\"content_hash\":\"");
    CHECK(test, posting_content_approval_of(posting_ask_bench_content(), posting_ask_bench_posts()->entries[0].post_id, &found));
    posting_book_shown_hash(&found, shown);
    for (size_t index = 0; index < EDITORIAL_HASH_BYTES; index++) {
        used += (size_t)snprintf(more + used, sizeof more - used, "%02x", (unsigned)shown[index]);
    }
    (void)snprintf(more + used, sizeof more - used, "\"");
    return ask_live_ask(test, POSTING_TOOL_APPROVE, more);
}

static void t_ask_live_a_correction_of_a_message_that_is_gone_is_not_approved(ctest_t *test) {
    ask_live_setup(test, true, EDITORIAL_POST_DRAFT);
    posting_ask_bench_content()->posts[0].older_live = 1u;
    CHECK_EQ_U64(test, ask_live_approve(test), 0);
    ask_live_setup(test, true, EDITORIAL_POST_DRAFT);
    posting_ask_bench_content()->posts[0].older_live = 1u;
    ask_live_goes();
    CHECK_EQ_U64(test, ask_live_approve(test), POSTING_REASON_APPROVAL_REFUSED);
    CHECK(test, strstr(ask_live_words, "a later look did not find this post on the channel") != NULL);
}

CTEST_SUITE("posting_ask_live", {"the_approval_ends_before_the_new_draft", t_ask_live_the_approval_ends_before_the_new_draft},
            {"an_open_draft_only_gets_the_next_text", t_ask_live_an_open_draft_only_gets_the_next_text},
            {"a_planned_post_that_is_not_online_stays_refused", t_ask_live_a_planned_post_that_is_not_online_stays_refused},
            {"a_channel_that_cannot_change_a_message_names_the_old_way", t_ask_live_a_channel_that_cannot_change_a_message_names_the_old_way},
            {"a_message_that_is_gone_is_not_corrected", t_ask_live_a_message_that_is_gone_is_not_corrected},
            {"a_correction_of_a_message_that_is_gone_is_not_approved", t_ask_live_a_correction_of_a_message_that_is_gone_is_not_approved})
