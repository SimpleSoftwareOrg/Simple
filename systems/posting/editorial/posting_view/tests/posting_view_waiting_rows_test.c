#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/view/rows/rows.h"
#include "systems/posting/editorial/posting_columns/posting_columns.h"
#include "systems/posting/editorial/posting_view/tests/posting_view_waiting_kit.h"

enum {
    WAIT_ROWS_IDS_MAX = 48,
    WAIT_ROWS_HEX_LEN = 32
};

static const uint64_t wait_rows_look_conn = 13835058055282163719u;
static const uint64_t wait_rows_text_conn = 7u;

static posting_view_bench wait_rows_bench;
static char wait_rows_digits[ROWS_DIGITS_BYTES];
static char wait_rows_text_ids[WAIT_ROWS_IDS_MAX][WAIT_ROWS_HEX_LEN + 1];

typedef struct wait_rows_reply {
    call_reply fixed;
    const unsigned char *tail;
    uint32_t tail_bytes;
    uint32_t events;
    uint32_t replies;
    uint32_t blob_parts;
    uint32_t blob_closes;
} wait_rows_reply;

typedef struct wait_rows_expect {
    const char *state;
    const char *state_words;
    const char *needs;
    const char *step;
    const char *title;
    const char *channel;
    const char *night;
    const char *post;
    const char *pub;
    const char *open;
    const char *beginning;
    const char *picture_state;
} wait_rows_expect;

static bool wait_rows_run(uint64_t conn, uint32_t offset, uint16_t limit, wait_rows_reply *out) {
    editorial_posting_answered answer = {.call = {.ticket = {.conn = conn, .person = 1u, .caller = 1u},
                                                  .address = {.system = 1u, .slot = 1u}},
                                         .action = POSTING_TOOL_WAITING,
                                         .outcome = 1u,
                                         .revision = offset,
                                         .count = limit};
    uint32_t count;
    *out = (wait_rows_reply){0};
    if (posting_view_bench_render(&wait_rows_bench, &answer, NULL, 0u) != EVTEST_OK) return false;
    count = evtest_output_count(&wait_rows_bench.kit.bench);
    out->events = count;
    out->replies = posting_view_bench_count(&wait_rows_bench, EDITORIAL_CALL_REPLY);
    out->blob_parts = posting_view_bench_count(&wait_rows_bench, EDITORIAL_IO_BLOB_PART);
    out->blob_closes = posting_view_bench_count(&wait_rows_bench, EDITORIAL_IO_BLOB_CLOSE);
    for (uint32_t index = 0u; index < count; index++) {
        ev_head head;
        const unsigned char *payload = NULL;
        if (!evtest_output(&wait_rows_bench.kit.bench, index, &head, &payload)) return false;
        if (head.kind != EDITORIAL_CALL_REPLY || head.len < CALL_REPLY_BYTES) continue;
        memcpy(&out->fixed, payload, sizeof out->fixed);
        out->tail = payload + CALL_REPLY_BYTES;
        out->tail_bytes = head.len - CALL_REPLY_BYTES;
    }
    return true;
}

static bool wait_rows_open_data(ctest_t *test, const wait_rows_reply *reply, rows_data *data) {
    rows_place bad = {0};
    CHECK_EQ_U64(test, reply->events, 1u);
    CHECK_EQ_U64(test, reply->replies, 1u);
    CHECK_EQ_U64(test, reply->blob_parts, 0u);
    CHECK_EQ_U64(test, reply->blob_closes, 0u);
    CHECK_EQ_U64(test, reply->fixed.is_error, 0u);
    CHECK_EQ_U64(test, reply->fixed.overflow, 0u);
    if (reply->tail_bytes == 0u) return false;
    CHECK(test, rows_data_open(data, reply->tail, reply->tail_bytes, &posting_columns_waiting_table));
    CHECK(test, !rows_data_unnamed(data, &bad));
    CHECK(test, !rows_data_idless(data, &bad));
    return true;
}

typedef struct wait_rows_cursor {
    const rows_data *data;
    rows_place place;
} wait_rows_cursor;

static void wait_rows_expect_cell(ctest_t *test, const wait_rows_cursor *cursor,
                                  const char *name, const char *want) {
    core_str_t got = rows_data_text(cursor->data, cursor->place, core_str_from_cstr(name), wait_rows_digits);
    if (want == NULL) {
        CHECK(test, got.ptr == NULL);
        return;
    }
    CHECK_EQ_U64(test, got.len, strlen(want));
    if (got.ptr != NULL) CHECK_EQ_MEM(test, got.ptr, got.len, want, strlen(want));
}

static uint32_t wait_rows_parse_text_ids(const char *text) {
    uint32_t found = 0u;
    const char *cursor = text;
    while (*cursor != '\0' && found < WAIT_ROWS_IDS_MAX) {
        const char *end = strchr(cursor, '\n');
        const char *id_at = NULL;
        if (strncmp(cursor, "post ", 5u) == 0) id_at = cursor + 5u;
        else if (strncmp(cursor, "pub ", 4u) == 0) id_at = cursor + 4u;
        if (id_at != NULL && (end == NULL || (size_t)(end - id_at) >= WAIT_ROWS_HEX_LEN)) {
            memcpy(wait_rows_text_ids[found], id_at, WAIT_ROWS_HEX_LEN);
            wait_rows_text_ids[found][WAIT_ROWS_HEX_LEN] = '\0';
            found += 1u;
        }
        if (end == NULL) break;
        cursor = end + 1u;
    }
    return found;
}

static void wait_rows_check_first(ctest_t *test, const wait_rows_cursor *cursor,
                                  const char *first_id, const wait_rows_expect *exp) {
    wait_rows_expect_cell(test, cursor, "id", first_id);
    wait_rows_expect_cell(test, cursor, "state", exp->state);
    wait_rows_expect_cell(test, cursor, "state_words", exp->state_words);
    wait_rows_expect_cell(test, cursor, "needs", exp->needs);
    wait_rows_expect_cell(test, cursor, "step", exp->step);
    wait_rows_expect_cell(test, cursor, "step_kind", "0");
    wait_rows_expect_cell(test, cursor, "title", exp->title);
    wait_rows_expect_cell(test, cursor, "channel", exp->channel);
    wait_rows_expect_cell(test, cursor, "night", exp->night);
    wait_rows_expect_cell(test, cursor, "post", exp->post);
    wait_rows_expect_cell(test, cursor, "pub", exp->pub);
    wait_rows_expect_cell(test, cursor, "open", exp->open);
    wait_rows_expect_cell(test, cursor, "beginning", exp->beginning);
    wait_rows_expect_cell(test, cursor, "picture_state", exp->picture_state);
    wait_rows_expect_cell(test, cursor, "lang", "EN");
    wait_rows_expect_cell(test, cursor, "test", "0");
    wait_rows_expect_cell(test, cursor, "can_approve", NULL);
}

static void wait_rows_compare_text_and_data(ctest_t *test, const wait_rows_expect *exp) {
    wait_rows_reply text_reply;
    wait_rows_reply data_reply;
    rows_data data;
    wait_rows_cursor cursor = {.data = &data};
    uint32_t text_count = 0u;
    uint32_t data_count = 0u;
    CHECK(test, wait_rows_run(wait_rows_text_conn, 0u, 16u, &text_reply));
    text_count = wait_rows_parse_text_ids(wait_rows_bench.rendered);
    CHECK(test, wait_rows_run(wait_rows_look_conn, 0u, 16u, &data_reply));
    CHECK(test, wait_rows_open_data(test, &data_reply, &data));
    while (rows_data_next(&data, &cursor.place)) {
        CHECK(test, data_count < text_count);
        if (data_count == 0u) wait_rows_check_first(test, &cursor, wait_rows_text_ids[0], exp);
        else wait_rows_expect_cell(test, &cursor, "id", wait_rows_text_ids[data_count]);
        data_count += 1u;
    }
    CHECK_EQ_U64(test, data_count, text_count);
}

static void wait_rows_seed_group_19(void) {
    editorial_post_approved approved = {.revision = 1u, .person = 1u};
    editorial_post_scheduled planned = {.revision = 1u, .channel = 1u, .due_utc = POSTING_VIEW_WAIT_KIT_NOW + 600};
    editorial_rule_quiet_date quiet = {.local_day = rules_local_day(&posting_view_bench_rules()->zone,
                                                                      POSTING_VIEW_WAIT_KIT_NOW)};
    ev_head app_head = {.len = sizeof approved, .kind = EDITORIAL_POST_APPROVED, .seq = 5u};
    ev_head plan_head = {.len = sizeof planned, .kind = EDITORIAL_POST_SCHEDULED, .seq = 10u};
    ev_head date_head = {.len = sizeof quiet, .kind = EDITORIAL_RULE_QUIET_DATE_SET, .seq = 500u};
    posting_view_bench_id(approved.post_id, 0x10u, 1u);
    posting_view_bench_id(planned.post_id, 0x10u, 1u);
    (void)schedule_fold(posting_view_bench_schedule(), &app_head, &approved);
    (void)schedule_fold(posting_view_bench_schedule(), &plan_head, &planned);
    (void)rules_fold(posting_view_bench_rules(), &date_head, &quiet);
    posting_view_wait_kit_post(1u, 1u, EDITORIAL_POST_SCHEDULED_STATE, POSTING_VIEW_WAIT_KIT_DAY);
}

static void wait_rows_seed_group_20(void) {
    publications_book *pubs = posting_view_bench_pubs();
    publications_record *rec;
    uint32_t slot;
    posting_view_wait_kit_channel(1u, "news", 1u, 0u);
    posting_view_wait_kit_post(1u, 1u, EDITORIAL_POST_SCHEDULED_STATE, POSTING_VIEW_WAIT_KIT_DAY);
    posting_view_wait_kit_pub(1u, 1u, EDITORIAL_PUB_FAILED_STATE, 0u);
    slot = pubs->count - 1u;
    rec = &pubs->records[slot];
    rec->actor = EDITORIAL_PUB_ACTOR_PERSON;
    (void)publications_key(rec->post_id, rec->revision, rec->channel, rec->pub_id);
    (void)posting_pub_index_insert(pubs->index, rec->pub_id, slot);
}

static const wait_rows_expect wait_rows_exp_group[POSTING_VIEW_GROUPS] = {
    [1] = {"needs_a_yes", "Needs a yes", "a picture is missing: this channel needs one, the post has none",
           "put the picture into the event's page in the calendar; the draft follows by itself, then approve it",
           "Pic Show", "News", "20834", "10000000000000000000000000000001", NULL,
           "post:10000000000000000000000000000001", "Post body", "0"},
    [2] = {"needs_a_yes", "Needs a yes",
           "the server's list of posts is full and does not hold this one, so Simple can neither send it nor change"
           " or delete it. If it is online, correct or delete it there by hand.",
           "If it is online, correct or delete it there by hand.",
           "(event not known)", "Channel 1", "20834", "10000000000000000000000000000002", NULL,
           "post:10000000000000000000000000000002", "Post body", "0"},
    [3] = {"text_is_old", "Text is old", "The event has changed, the text is old", NULL,
           "(event not known)", "Channel 1", "20834", "10000000000000000000000000000003", NULL,
           "post:10000000000000000000000000000003", "Post body", "0"},
    [4] = {"waits_for_the_others", "Waits for the others", "held for the week's batch: 1 of 2 approved",
           "this post is approved already and waits for post 10000000000000000000000000000002: do first what its own row says, or withdraw it",
           "(event not known)", "Channel 1", "20834", "10000000000000000000000000000001",
           "5bff8bc9db682be8c4759018a575fbdb", "post:10000000000000000000000000000001", "Post body", "0"},
    [5] = {"needs_help", "Needs help", "The sending stopped and waits for help", NULL,
           "(event not known)", "Channel 1", "20834", "10000000000000000000000000000001",
           "30000000000000000000000000000001", "post:10000000000000000000000000000001", "Post body", "0"},
    [6] = {"not_sure", "Not sure", "the channel's answer was lost; the old text is online, the new one may be",
           "nothing yet: wait a minute, then call alerts again; it then names resolve to settle this",
           "(event not known)", "Channel 1", "20834", "10000000000000000000000000000002",
           "30000000000000000000000000000002", "post:10000000000000000000000000000002", "Post body", "0"},
    [7] = {"by_hand", "By hand", "To be posted by hand",
           "post it by hand, manual_pack shows it; then call manual_posted, or manual_skip if it will not be posted",
           "(event not known)", "Channel 1", "20834", "10000000000000000000000000000003",
           "30000000000000000000000000000003", "post:10000000000000000000000000000003", "Post body", "0"},
    [8] = {"stopped", "Stopped", "The channel is stopped", NULL,
           "(event not known)", "News", "20834", "10000000000000000000000000000001",
           "30000000000000000000000000000001", "post:10000000000000000000000000000001", "Post body", "0"},
    [9] = {"too_late", "Too late", "Missed its time",
           "schedule it again with at=now or a new time, or withdraw it",
           "(event not known)", "Channel 1", "20834", "10000000000000000000000000000001", NULL,
           "post:10000000000000000000000000000001", "Post body", "0"},
    [10] = {"needs_a_new_yes", "Needs a new yes", "Its approval no longer counts", NULL,
            "(event not known)", "Channel 1", "20834", "10000000000000000000000000000002", NULL,
            "post:10000000000000000000000000000002", "Post body", "0"},
    [11] = {"not_sent", "Not sent", "remote refused", NULL,
            "(event not known)", "Channel 1", "20834", "10000000000000000000000000000002",
            "30000000000000000000000000000002", "post:10000000000000000000000000000002", "Post body", "0"},
    [12] = {"no_time_yet", "No time yet", "Approved, no time yet", NULL,
            "(event not known)", "Channel 1", "20834", "10000000000000000000000000000003", NULL,
            "post:10000000000000000000000000000003", "Post body", "0"},
    [13] = {"has_begun", "Has begun", "not sent: the event has begun",
            "nothing, this row ends with the event",
            "(event not known)", "Channel 1", "20833", "10000000000000000000000000000005", NULL,
            "post:10000000000000000000000000000005", "Post body", "0"},
    [14] = {"out_of_date", "Out of date", "Posted, but no longer wanted as it is", NULL,
            "(written by a person)", "Channel 1", "20834", "10000000000000000000000000000004", NULL,
            "post:10000000000000000000000000000004", "Post body", "0"},
    [15] = {"no_address", "No address", "this post goes nowhere: channel 1 has no default destination",
            "set it with route_ids_set, route_id 0 and channel 1, then the post goes out at its time",
            "(event not known)", "News", "20834", "10000000000000000000000000000001", NULL,
            "post:10000000000000000000000000000001", "Post body", "0"},
    [16] = {"stopped", "Stopped", "The channel is stopped",
            "nothing: Simple sends the post by itself after the pause, if it is not more than 6 h late by then",
            "(event not known)", "News", "20834", "10000000000000000000000000000001",
            "30000000000000000000000000000001", "post:10000000000000000000000000000001", "Post body", "0"},
    [17] = {"waits", "Waits", "this channel has another destination since then, so Simple cannot change the old post",
            "if the old text is right, or you correct it there by hand, call reject;"
            " if the destination was changed by mistake, set it again with route_ids_set,"
            " that holds for every post that goes there; then call reject, edit and approve",
            "Held Back", "News", "20834", "10000000000000000000000000000002", NULL,
            "post:10000000000000000000000000000002", "Post body", "0"},
    [18] = {"switched_off", "Switched off", "The channel is switched off",
            "enable the channel again, then switch it on with switch_set: then it goes out by itself, if it is not more than 6 h late by then",
            "(event not known)", "News", "20834", "10000000000000000000000000000003",
            "30000000000000000000000000000003", "post:10000000000000000000000000000003", "Post body", "0"},
    [19] = {"quiet_day", "Quiet day",
            "its day became a quiet day after its time was set, so it does not go out on that day",
            "withdraw it, or schedule it for a day that is not quiet",
            "(event not known)", "Channel 1", "20834", "10000000000000000000000000000001", NULL,
            "post:10000000000000000000000000000001", "Post body", "0"},
    [20] = {"not_sent", "Not sent", "a person reported that it was not posted",
            "look at it with show, then withdraw it, call edit, approve it and schedule it again; or only withdraw it",
            "(event not known)", "News", "20834", "10000000000000000000000000000001", NULL,
            "post:10000000000000000000000000000001", "Post body", "0"},
};

static void t_waiting_rows_groups_1_to_6(ctest_t *test) {
    CHECK(test, posting_view_wait_kit_open(&wait_rows_bench));
    posting_view_wait_kit_text_row(1u, POSTING_VIEW_GROUP_PICTURES);
    wait_rows_compare_text_and_data(test, &wait_rows_exp_group[1]);
    CHECK(test, posting_view_wait_kit_open(&wait_rows_bench));
    posting_view_wait_kit_text_row(2u, POSTING_VIEW_GROUP_DRAFTS);
    wait_rows_compare_text_and_data(test, &wait_rows_exp_group[2]);
    CHECK(test, posting_view_wait_kit_open(&wait_rows_bench));
    posting_view_wait_kit_text_row(3u, POSTING_VIEW_GROUP_STALE);
    wait_rows_compare_text_and_data(test, &wait_rows_exp_group[3]);
    CHECK(test, posting_view_wait_kit_open(&wait_rows_bench));
    CHECK_EQ_U64(test, rules_apply_week_batch(posting_view_bench_rules(), 1u, 1u), RULES_OK);
    posting_view_wait_kit_post(1u, 1u, EDITORIAL_POST_APPROVED_STATE, POSTING_VIEW_WAIT_KIT_DAY);
    posting_view_wait_kit_post(2u, 1u, EDITORIAL_POST_DRAFT, POSTING_VIEW_WAIT_KIT_DAY);
    memcpy(posting_view_bench_posts()->entries[1].event_id, posting_view_bench_posts()->entries[0].event_id, EDITORIAL_ID_BYTES);
    wait_rows_compare_text_and_data(test, &wait_rows_exp_group[4]);
    CHECK(test, posting_view_wait_kit_open(&wait_rows_bench));
    posting_view_wait_kit_post(1u, 1u, EDITORIAL_POST_SCHEDULED_STATE, POSTING_VIEW_WAIT_KIT_DAY);
    posting_view_wait_kit_pub(1u, 1u, EDITORIAL_PUB_WAITS_PERSON_STATE, EDITORIAL_WAIT_CHALLENGE);
    wait_rows_compare_text_and_data(test, &wait_rows_exp_group[5]);
    CHECK(test, posting_view_wait_kit_open(&wait_rows_bench));
    posting_view_wait_kit_post(2u, 1u, EDITORIAL_POST_SCHEDULED_STATE, POSTING_VIEW_WAIT_KIT_DAY);
    posting_view_wait_kit_pub(2u, 1u, EDITORIAL_PUB_UNKNOWN_STATE, 0u);
    wait_rows_compare_text_and_data(test, &wait_rows_exp_group[6]);
}

static void t_waiting_rows_groups_7_to_13(ctest_t *test) {
    CHECK(test, posting_view_wait_kit_open(&wait_rows_bench));
    posting_view_wait_kit_post(3u, 1u, EDITORIAL_POST_SCHEDULED_STATE, POSTING_VIEW_WAIT_KIT_DAY);
    posting_view_wait_kit_pub(3u, 1u, EDITORIAL_PUB_WAITS_PERSON_STATE, EDITORIAL_WAIT_MANUAL);
    wait_rows_compare_text_and_data(test, &wait_rows_exp_group[7]);
    CHECK(test, posting_view_wait_kit_open(&wait_rows_bench));
    posting_view_wait_kit_seed_stopped(1u, POSTING_VIEW_WAIT_KIT_STOP_HALTED);
    wait_rows_compare_text_and_data(test, &wait_rows_exp_group[8]);
    CHECK(test, posting_view_wait_kit_open(&wait_rows_bench));
    posting_view_wait_kit_state_row(1u, POSTING_VIEW_GROUP_MISSED);
    wait_rows_compare_text_and_data(test, &wait_rows_exp_group[9]);
    CHECK(test, posting_view_wait_kit_open(&wait_rows_bench));
    posting_view_wait_kit_state_row(2u, POSTING_VIEW_GROUP_LOST);
    wait_rows_compare_text_and_data(test, &wait_rows_exp_group[10]);
    CHECK(test, posting_view_wait_kit_open(&wait_rows_bench));
    posting_view_wait_kit_post(2u, 1u, EDITORIAL_POST_SCHEDULED_STATE, POSTING_VIEW_WAIT_KIT_DAY);
    posting_view_wait_kit_pub(2u, 1u, EDITORIAL_PUB_FAILED_STATE, 0u);
    posting_view_wait_kit_pub_text(0u, "remote refused");
    wait_rows_compare_text_and_data(test, &wait_rows_exp_group[11]);
    CHECK(test, posting_view_wait_kit_open(&wait_rows_bench));
    posting_view_wait_kit_state_row(3u, POSTING_VIEW_GROUP_NO_TIME);
    wait_rows_compare_text_and_data(test, &wait_rows_exp_group[12]);
    CHECK(test, posting_view_wait_kit_open(&wait_rows_bench));
    posting_view_wait_kit_text_row(5u, POSTING_VIEW_GROUP_BEGUN);
    wait_rows_compare_text_and_data(test, &wait_rows_exp_group[13]);
}

static void t_waiting_rows_groups_14_to_19(ctest_t *test) {
    CHECK(test, posting_view_wait_kit_open(&wait_rows_bench));
    posting_view_wait_kit_text_row(4u, POSTING_VIEW_GROUP_KEPT);
    wait_rows_compare_text_and_data(test, &wait_rows_exp_group[14]);
    CHECK(test, posting_view_wait_kit_open(&wait_rows_bench));
    posting_view_wait_kit_seed_nowhere(1u, false);
    wait_rows_compare_text_and_data(test, &wait_rows_exp_group[15]);
    CHECK(test, posting_view_wait_kit_open(&wait_rows_bench));
    posting_view_wait_kit_seed_stopped(1u, POSTING_VIEW_WAIT_KIT_STOP_PAUSED);
    wait_rows_compare_text_and_data(test, &wait_rows_exp_group[16]);
    CHECK(test, posting_view_wait_kit_open(&wait_rows_bench));
    posting_view_wait_kit_seed_held_back(2u);
    wait_rows_compare_text_and_data(test, &wait_rows_exp_group[17]);
    CHECK(test, posting_view_wait_kit_open(&wait_rows_bench));
    posting_view_wait_kit_seed_stopped(3u, POSTING_VIEW_WAIT_KIT_STOP_DISABLED);
    wait_rows_compare_text_and_data(test, &wait_rows_exp_group[18]);
    CHECK(test, posting_view_wait_kit_open(&wait_rows_bench));
    wait_rows_seed_group_19();
    wait_rows_compare_text_and_data(test, &wait_rows_exp_group[19]);
    CHECK(test, posting_view_wait_kit_open(&wait_rows_bench));
    wait_rows_seed_group_20();
    wait_rows_compare_text_and_data(test, &wait_rows_exp_group[20]);
}

CTEST_SUITE("posting_view_waiting_rows",
            {"groups_1_to_6", t_waiting_rows_groups_1_to_6},
            {"groups_7_to_13", t_waiting_rows_groups_7_to_13},
            {"groups_14_to_19", t_waiting_rows_groups_14_to_19})
