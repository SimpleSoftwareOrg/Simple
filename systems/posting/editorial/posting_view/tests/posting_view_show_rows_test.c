#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/view/rows/rows.h"
#include "systems/posting/editorial/posting_columns/posting_columns.h"
#include "systems/posting/editorial/posting_view/tests/posting_view_show_kit.h"

static const uint64_t show_rows_look_conn = 13835058055282163719u;

static posting_view_bench show_rows_bench;
static posting_view_scratch show_rows_scratch;
static posting_parts show_rows_parts;
static char show_rows_sheet[POSTING_VIEW_SHOW_MAX];
static char show_rows_digits[ROWS_DIGITS_BYTES];
static rows_data show_rows_data;
static unsigned char show_rows_before_posts[sizeof(posts_state)];
static unsigned char show_rows_before_pubs[sizeof(publications_book)];
static unsigned char show_rows_before_alerts[sizeof(posting_alerts_state)];
static unsigned char show_rows_before_content[sizeof(posting_content_state)];
static unsigned char show_rows_before_drafting[sizeof(drafting_state)];

typedef struct show_rows_reply {
    call_reply fixed;
    const unsigned char *tail;
    uint32_t tail_bytes;
    uint32_t events;
    uint32_t replies;
    uint32_t blob_parts;
    uint32_t blob_closes;
} show_rows_reply;

typedef struct show_rows_expect {
    const char *state;
    const char *state_short;
    const char *channel_state;
    const char *deed;
    const char *can_approve;
    const char *can_delete;
    const char *picture_state;
    const char *unread;
    const char *pub_present;
} show_rows_expect;

static posting_view_facts show_rows_facts(void) {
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

static bool show_rows_has_bytes(const unsigned char *hay, size_t hay_len, const char *needle) {
    size_t needle_len = strlen(needle);
    if (needle_len == 0u || hay == NULL || hay_len < needle_len) return false;
    for (size_t start = 0u; start + needle_len <= hay_len; start++) {
        if (memcmp(hay + start, needle, needle_len) == 0) return true;
    }
    return false;
}

static bool show_rows_run(posting_view_show_kit_case which, show_rows_reply *out) {
    editorial_posting_answered ans = {.call = {.ticket = {.conn = show_rows_look_conn, .person = 1u, .caller = 1u},
                                               .address = {.system = 1u, .slot = 1u}},
                                      .action = POSTING_TOOL_SHOW, .outcome = 1u, .has_blob = 1u};
    uint32_t count;
    *out = (show_rows_reply){0};
    posting_view_bench_id(ans.post_id, 0x10u, which == SHOW_KIT_UNKNOWN_ID ? 99u : POSTING_VIEW_SHOW_KIT_POST);
    if (posting_view_bench_render(&show_rows_bench, &ans, NULL, 0u) != EVTEST_OK) return false;
    count = evtest_output_count(&show_rows_bench.kit.bench);
    out->events = count;
    out->replies = posting_view_bench_count(&show_rows_bench, EDITORIAL_CALL_REPLY);
    out->blob_parts = posting_view_bench_count(&show_rows_bench, EDITORIAL_IO_BLOB_PART);
    out->blob_closes = posting_view_bench_count(&show_rows_bench, EDITORIAL_IO_BLOB_CLOSE);
    for (uint32_t idx = 0u; idx < count; idx++) {
        ev_head head;
        const unsigned char *payload = NULL;
        if (!evtest_output(&show_rows_bench.kit.bench, idx, &head, &payload)) return false;
        if (head.kind != EDITORIAL_CALL_REPLY || head.len < CALL_REPLY_BYTES) continue;
        memcpy(&out->fixed, payload, sizeof out->fixed);
        out->tail = payload + CALL_REPLY_BYTES;
        out->tail_bytes = head.len - CALL_REPLY_BYTES;
    }
    return true;
}

static core_str_t show_rows_cell(const rows_data *data, rows_place place, const char *name) {
    return rows_data_text(data, place, core_str_from_cstr(name), show_rows_digits);
}

static void show_rows_check_cell(ctest_t *test, rows_place place, const char *name, const char *want) {
    core_str_t got = show_rows_cell(&show_rows_data, place, name);
    if (want == NULL) {
        CHECK(test, got.ptr == NULL);
        return;
    }
    CHECK_EQ_U64(test, got.len, strlen(want));
    if (got.ptr != NULL) CHECK_EQ_MEM(test, got.ptr, got.len, want, strlen(want));
}

static void show_rows_check_part(ctest_t *test, rows_place place, const posting_view_buf *sheet, posting_part part) {
    static const char *const names[POSTING_PARTS] = {
        [POSTING_PART_STATE] = "state_says",
        [POSTING_PART_REASON] = "needs",
        [POSTING_PART_DO] = "step",
        [POSTING_PART_PROPOSED] = "leaves_words",
        [POSTING_PART_AFTER] = "deed_words",
        [POSTING_PART_HASH] = "hash",
        [POSTING_PART_BUTTON] = "button",
        [POSTING_PART_PLACE] = "goes_to",
        [POSTING_PART_WRITTEN] = "written"};
    core_str_t want = posting_view_buf_part_of(sheet, part);
    core_str_t got = show_rows_cell(&show_rows_data, place, names[part]);
    if (want.len == 0u) {
        if (part == POSTING_PART_REASON && got.ptr != NULL) {
            CHECK(test, show_rows_has_bytes((const unsigned char *)sheet->data, sheet->used, "cannot go out: "));
            return;
        }
        if (part == POSTING_PART_DO && got.ptr != NULL) {
            CHECK_EQ_MEM(test, show_rows_cell(&show_rows_data, place, "can_approve").ptr, 1u, "0", 1u);
            return;
        }
        if (part != POSTING_PART_PROPOSED) CHECK(test, got.ptr == NULL);
        return;
    }
    CHECK_EQ_U64(test, got.len, want.len);
    if (got.ptr != NULL) CHECK_EQ_MEM(test, got.ptr, got.len, want.ptr, want.len);
}

static void show_rows_snapshot_books(void) {
    memcpy(show_rows_before_posts, posting_view_bench_posts(), sizeof show_rows_before_posts);
    memcpy(show_rows_before_pubs, posting_view_bench_pubs(), sizeof show_rows_before_pubs);
    memcpy(show_rows_before_alerts, posting_view_bench_alerts(), sizeof show_rows_before_alerts);
    memcpy(show_rows_before_content, posting_view_bench_content(), sizeof show_rows_before_content);
    memcpy(show_rows_before_drafting, posting_view_bench_drafting(), sizeof show_rows_before_drafting);
}

static void show_rows_check_books(ctest_t *test) {
    CHECK(test, memcmp(show_rows_before_posts, posting_view_bench_posts(), sizeof show_rows_before_posts) == 0);
    CHECK(test, memcmp(show_rows_before_pubs, posting_view_bench_pubs(), sizeof show_rows_before_pubs) == 0);
    CHECK(test, memcmp(show_rows_before_alerts, posting_view_bench_alerts(), sizeof show_rows_before_alerts) == 0);
    CHECK(test, memcmp(show_rows_before_content, posting_view_bench_content(), sizeof show_rows_before_content) == 0);
    CHECK(test, memcmp(show_rows_before_drafting, posting_view_bench_drafting(), sizeof show_rows_before_drafting) == 0);
}

static void show_rows_check_fields(ctest_t *test, rows_place place, const show_rows_expect *expect) {
    show_rows_check_cell(test, place, "state", expect->state);
    show_rows_check_cell(test, place, "state_words", expect->state_short);
    show_rows_check_cell(test, place, "channel_state", expect->channel_state);
    show_rows_check_cell(test, place, "deed", expect->deed);
    show_rows_check_cell(test, place, "can_approve", expect->can_approve);
    show_rows_check_cell(test, place, "can_delete", expect->can_delete);
    show_rows_check_cell(test, place, "picture_state", expect->picture_state);
    show_rows_check_cell(test, place, "unread", expect->unread);
    if (expect->pub_present != NULL) CHECK(test, show_rows_cell(&show_rows_data, place, "pub").ptr != NULL);
    else CHECK(test, show_rows_cell(&show_rows_data, place, "pub").ptr == NULL);
}

static void show_rows_check_all_parts(ctest_t *test, rows_place place) {
    posting_view_facts facts = show_rows_facts();
    uint8_t post_id[EDITORIAL_ID_BYTES];
    posting_view_buf sheet = {.data = show_rows_sheet, .cap = sizeof show_rows_sheet - 1u, .parts = &show_rows_parts};
    posting_view_bench_id(post_id, 0x10u, POSTING_VIEW_SHOW_KIT_POST);
    show_rows_parts = (posting_parts){0};
    CHECK(test, posting_view_show_sheet(&facts, &show_rows_scratch, post_id, &sheet));
    show_rows_check_part(test, place, &sheet, POSTING_PART_STATE);
    show_rows_check_part(test, place, &sheet, POSTING_PART_REASON);
    show_rows_check_part(test, place, &sheet, POSTING_PART_DO);
    show_rows_check_part(test, place, &sheet, POSTING_PART_PROPOSED);
    show_rows_check_part(test, place, &sheet, POSTING_PART_AFTER);
    show_rows_check_part(test, place, &sheet, POSTING_PART_HASH);
    show_rows_check_part(test, place, &sheet, POSTING_PART_BUTTON);
    show_rows_check_part(test, place, &sheet, POSTING_PART_PLACE);
    show_rows_check_part(test, place, &sheet, POSTING_PART_WRITTEN);
}

static void show_rows_check_case(ctest_t *test, posting_view_show_kit_case which,
                                 const show_rows_expect *expect) {
    show_rows_reply reply;
    rows_place place = {0};
    rows_place bad = {0};
    CHECK(test, posting_view_show_kit_open(&show_rows_bench));
    posting_view_show_kit_seed(which);
    show_rows_snapshot_books();
    CHECK(test, show_rows_run(which, &reply));
    show_rows_check_books(test);
    CHECK_EQ_U64(test, reply.events, 1u);
    CHECK_EQ_U64(test, reply.replies, 1u);
    CHECK_EQ_U64(test, reply.blob_parts, 0u);
    CHECK_EQ_U64(test, reply.blob_closes, 0u);
    CHECK_EQ_U64(test, reply.fixed.is_error, 0u);
    CHECK_EQ_U64(test, reply.fixed.overflow, 0u);
    CHECK(test, !show_rows_has_bytes(reply.tail, reply.tail_bytes, "-1001234567890"));
    CHECK(test, rows_data_open(&show_rows_data, reply.tail, reply.tail_bytes, &posting_columns_show_table));
    CHECK(test, !rows_data_unnamed(&show_rows_data, &bad));
    CHECK(test, !rows_data_idless(&show_rows_data, &bad));
    CHECK(test, rows_data_next(&show_rows_data, &place));
    show_rows_check_fields(test, place, expect);
    show_rows_check_all_parts(test, place);
    CHECK(test, !rows_data_next(&show_rows_data, &place));
}

static void t_show_rows_drafts(ctest_t *test) {
    static const show_rows_expect ready = {
        .state = "needs_a_yes", .state_short = "Needs a yes", .channel_state = "on",
        .deed = "1", .can_approve = "1", .can_delete = "1", .picture_state = "1", .unread = "0"};
    static const show_rows_expect needs = {
        .state = "needs_a_yes", .state_short = "Needs a yes", .channel_state = "on",
        .deed = NULL, .can_approve = "0", .can_delete = "1", .picture_state = "0", .unread = "0"};
    static const show_rows_expect typed = {
        .state = "needs_a_yes", .state_short = "Needs a yes", .channel_state = "on",
        .deed = NULL, .can_approve = "0", .can_delete = "1", .picture_state = "0", .unread = "0"};
    static const show_rows_expect no_dest = {
        .state = "needs_a_yes", .state_short = "Needs a yes", .channel_state = "on",
        .deed = "1", .can_approve = "1", .can_delete = "1", .picture_state = "0", .unread = "0"};
    show_rows_check_case(test, SHOW_KIT_DRAFT_READY, &ready);
    show_rows_check_case(test, SHOW_KIT_DRAFT_NEEDS, &needs);
    show_rows_check_case(test, SHOW_KIT_DRAFT_TWO_SHORT, &needs);
    show_rows_check_case(test, SHOW_KIT_DRAFT_TYPED, &typed);
    show_rows_check_case(test, SHOW_KIT_NO_DESTINATION, &no_dest);
    show_rows_check_case(test, SHOW_KIT_NO_TEXT, &needs);
}

static void t_show_rows_sent_and_failed(ctest_t *test) {
    static const show_rows_expect planned = {
        .state = "planned", .state_short = "Planned", .channel_state = "on",
        .deed = NULL, .can_approve = "0", .can_delete = "1", .picture_state = "0", .unread = "0", .pub_present = "1"};
    static const show_rows_expect sending = {
        .state = "stopped", .state_short = "Stopped", .channel_state = "stopped",
        .deed = NULL, .can_approve = "0", .can_delete = "1", .picture_state = "0", .unread = "0", .pub_present = "1"};
    static const show_rows_expect posted = {
        .state = "posted", .state_short = "Posted", .channel_state = "on",
        .deed = NULL, .can_approve = "0", .can_delete = "1", .picture_state = "0", .unread = "0", .pub_present = "1"};
    static const show_rows_expect failed = {
        .state = "not_sent", .state_short = "Not sent", .channel_state = "on",
        .deed = NULL, .can_approve = "0", .can_delete = "1", .picture_state = "0", .unread = "0", .pub_present = "1"};
    static const show_rows_expect unknown = {
        .state = "not_sure", .state_short = "Not sure", .channel_state = "on",
        .deed = NULL, .can_approve = "0", .can_delete = "1", .picture_state = "0", .unread = "0", .pub_present = "1"};
    static const show_rows_expect missed = {
        .state = "too_late", .state_short = "Too late", .channel_state = "on",
        .deed = NULL, .can_approve = "0", .can_delete = "1", .picture_state = "0", .unread = "0"};
    show_rows_check_case(test, SHOW_KIT_APPROVED_PLANNED, &planned);
    show_rows_check_case(test, SHOW_KIT_BEING_SENT, &sending);
    show_rows_check_case(test, SHOW_KIT_POSTED_ADDRESS, &posted);
    show_rows_check_case(test, SHOW_KIT_FAILED, &failed);
    show_rows_check_case(test, SHOW_KIT_UNKNOWN, &unknown);
    show_rows_check_case(test, SHOW_KIT_MISSED, &missed);
}

static void t_show_rows_changes_and_channels(ctest_t *test) {
    static const show_rows_expect wait_edit = {
        .state = "needs_a_yes", .state_short = "Needs a yes", .channel_state = "on",
        .deed = "3", .can_approve = "1", .can_delete = "1", .picture_state = "0", .unread = "0"};
    static const show_rows_expect no_edit = {
        .state = "needs_a_yes", .state_short = "Needs a yes", .channel_state = "on",
        .deed = "3", .can_approve = "0", .can_delete = "0", .picture_state = "0", .unread = "0"};
    static const show_rows_expect stopped = {
        .state = "stopped", .state_short = "Stopped", .channel_state = "stopped",
        .deed = NULL, .can_approve = "0", .can_delete = "1", .picture_state = "0", .unread = "0", .pub_present = "1"};
    static const show_rows_expect off = {
        .state = "stopped", .state_short = "Stopped", .channel_state = "off",
        .deed = NULL, .can_approve = "0", .can_delete = "1", .picture_state = "0", .unread = "0", .pub_present = "1"};
    static const show_rows_expect manual = {
        .state = "needs_a_yes", .state_short = "Needs a yes", .channel_state = "by_hand",
        .deed = "1", .can_approve = "1", .can_delete = "0", .picture_state = "0", .unread = "0"};
    show_rows_check_case(test, SHOW_KIT_CHANGE_CAN_EDIT, &wait_edit);
    show_rows_check_case(test, SHOW_KIT_CHANGE_NO_EDIT, &no_edit);
    show_rows_check_case(test, SHOW_KIT_CHANNEL_STOPPED, &stopped);
    show_rows_check_case(test, SHOW_KIT_CHANNEL_OFF, &off);
    show_rows_check_case(test, SHOW_KIT_CHANNEL_MANUAL, &manual);
    show_rows_check_case(test, SHOW_KIT_TAKEN_DOWN_TWICE, &wait_edit);
}

static void t_show_rows_removed_and_lists(ctest_t *test) {
    static const show_rows_expect withdrawn = {
        .state = "taken_back", .state_short = "Taken back", .channel_state = "on",
        .deed = NULL, .can_approve = "0", .can_delete = "1", .picture_state = "0", .unread = "0", .pub_present = "1"};
    static const show_rows_expect hidden = {
        .state = "posted", .state_short = "Posted", .channel_state = "on",
        .deed = NULL, .can_approve = "0", .can_delete = "1", .picture_state = "0", .unread = "0", .pub_present = "1"};
    static const show_rows_expect removed = {
        .state = "taken_back", .state_short = "Taken back", .channel_state = "on",
        .deed = NULL, .can_approve = "0", .can_delete = "1", .picture_state = "0", .unread = "60"};
    static const show_rows_expect rejected = {
        .state = "taken_back", .state_short = "Taken back", .channel_state = "on",
        .deed = NULL, .can_approve = "0", .can_delete = "1", .picture_state = "0", .unread = "0"};
    static const show_rows_expect cyrillic = {
        .state = "needs_a_yes", .state_short = "Needs a yes", .channel_state = "on",
        .deed = "1", .can_approve = "1", .can_delete = "1", .picture_state = "0", .unread = "0"};
    static const show_rows_expect four_pics = {
        .state = "needs_a_yes", .state_short = "Needs a yes", .channel_state = "on",
        .deed = NULL, .can_approve = "0", .can_delete = "1", .picture_state = "1", .unread = "0"};
    static const show_rows_expect pubs_17 = {
        .state = "planned", .state_short = "Planned", .channel_state = "on",
        .deed = NULL, .can_approve = "0", .can_delete = "1", .picture_state = "0", .unread = "0"};
    show_rows_check_case(test, SHOW_KIT_WITHDRAWN_ONLINE, &withdrawn);
    show_rows_check_case(test, SHOW_KIT_EVENT_HIDDEN, &hidden);
    show_rows_check_case(test, SHOW_KIT_EVENT_REMOVED, &removed);
    show_rows_check_case(test, SHOW_KIT_REJECTED, &rejected);
    show_rows_check_case(test, SHOW_KIT_CYRILLIC_8192, &cyrillic);
    show_rows_check_case(test, SHOW_KIT_FOUR_PICTURES_ONE_BAD, &four_pics);
    show_rows_check_case(test, SHOW_KIT_PUBS_17, &pubs_17);
}

static void t_show_rows_unknown_id_refusal(ctest_t *test) {
    show_rows_reply reply;
    CHECK(test, posting_view_show_kit_open(&show_rows_bench));
    CHECK(test, show_rows_run(SHOW_KIT_UNKNOWN_ID, &reply));
    CHECK_EQ_U64(test, reply.events, 1u);
    CHECK_EQ_U64(test, reply.replies, 1u);
    CHECK_EQ_U64(test, reply.blob_parts, 0u);
    CHECK_EQ_U64(test, reply.blob_closes, 0u);
    CHECK_EQ_U64(test, reply.fixed.is_error, 1u);
    CHECK_EQ_U64(test, reply.tail_bytes, 0u);
}

CTEST_SUITE("posting_view_show_rows",
            {"drafts", t_show_rows_drafts},
            {"sent_and_failed", t_show_rows_sent_and_failed},
            {"changes_and_channels", t_show_rows_changes_and_channels},
            {"removed_and_lists", t_show_rows_removed_and_lists},
            {"unknown_id_refusal", t_show_rows_unknown_id_refusal})
