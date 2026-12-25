#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/view/rows/rows.h"
#include "systems/posting/editorial/posting_ask/posting_ask.h"
#include "systems/posting/editorial/posting_columns/posting_columns.h"
#include "systems/posting/editorial/posting_view/tests/posting_view_waiting_kit.h"
#include "systems/posting/shared/posting_content/tests/posting_content_kit.h"

enum {
    WAIT_EDGE_CYRILLIC_LEN = 8192
};

static const uint64_t wait_edge_look_conn = 13835058055282163719u;
static const uint64_t wait_edge_text_conn = 7u;

static posting_view_bench wait_edge_bench;
static char wait_edge_digits[ROWS_DIGITS_BYTES];
static char wait_edge_cyrillic[WAIT_EDGE_CYRILLIC_LEN];
static unsigned char wait_edge_before_posts[sizeof(posts_state)];
static unsigned char wait_edge_before_pubs[sizeof(publications_book)];
static unsigned char wait_edge_before_alerts[sizeof(posting_alerts_state)];
static posting_route_ids wait_edge_place_ids;
static editorial_post_drafted wait_edge_draft_fact;
static posting_ask_scratch wait_edge_judge;

typedef struct wait_edge_reply {
    call_reply fixed;
    const unsigned char *tail;
    uint32_t tail_bytes;
    uint32_t events;
    uint32_t replies;
    uint32_t blob_parts;
    uint32_t blob_closes;
} wait_edge_reply;

static bool wait_edge_run(uint64_t conn, uint32_t offset, uint16_t limit, wait_edge_reply *out) {
    editorial_posting_answered answer = {.call = {.ticket = {.conn = conn, .person = 1u, .caller = 1u},
                                                  .address = {.system = 1u, .slot = 1u}},
                                         .action = POSTING_TOOL_WAITING,
                                         .outcome = 1u,
                                         .revision = offset,
                                         .count = limit};
    uint32_t count;
    *out = (wait_edge_reply){0};
    if (posting_view_bench_render(&wait_edge_bench, &answer, NULL, 0u) != EVTEST_OK) return false;
    count = evtest_output_count(&wait_edge_bench.kit.bench);
    out->events = count;
    out->replies = posting_view_bench_count(&wait_edge_bench, EDITORIAL_CALL_REPLY);
    out->blob_parts = posting_view_bench_count(&wait_edge_bench, EDITORIAL_IO_BLOB_PART);
    out->blob_closes = posting_view_bench_count(&wait_edge_bench, EDITORIAL_IO_BLOB_CLOSE);
    for (uint32_t index = 0u; index < count; index++) {
        ev_head head;
        const unsigned char *payload = NULL;
        if (!evtest_output(&wait_edge_bench.kit.bench, index, &head, &payload)) return false;
        if (head.kind != EDITORIAL_CALL_REPLY || head.len < CALL_REPLY_BYTES) continue;
        memcpy(&out->fixed, payload, sizeof out->fixed);
        out->tail = payload + CALL_REPLY_BYTES;
        out->tail_bytes = head.len - CALL_REPLY_BYTES;
    }
    return true;
}

static bool wait_edge_open_data(ctest_t *test, const wait_edge_reply *reply, rows_data *data) {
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

typedef struct wait_edge_cursor {
    const rows_data *data;
    rows_place place;
} wait_edge_cursor;

typedef struct wait_edge_want {
    uint64_t rest;
    uint32_t offset;
    uint32_t seen;
    uint16_t limit;
    uint8_t reserved[6];
} wait_edge_want;

static core_str_t wait_edge_cell(const rows_data *data, rows_place place, const char *name) {
    return rows_data_text(data, place, core_str_from_cstr(name), wait_edge_digits);
}

static void wait_edge_expect_cell(ctest_t *test, const wait_edge_cursor *cursor,
                                  const char *name, const char *want) {
    core_str_t got = wait_edge_cell(cursor->data, cursor->place, name);
    if (want == NULL) {
        CHECK(test, got.ptr == NULL);
        return;
    }
    CHECK_EQ_U64(test, got.len, strlen(want));
    if (got.ptr != NULL) CHECK_EQ_MEM(test, got.ptr, got.len, want, strlen(want));
}

static bool wait_edge_bytes_have(const unsigned char *hay, size_t hay_len, const char *needle) {
    size_t needle_len = strlen(needle);
    if (needle_len == 0u || hay == NULL || hay_len < needle_len) return false;
    for (size_t start = 0u; start + needle_len <= hay_len; start++) {
        if (memcmp(hay + start, needle, needle_len) == 0) return true;
    }
    return false;
}

static void wait_edge_check_count(ctest_t *test, wait_edge_want want) {
    wait_edge_reply reply;
    rows_data data;
    rows_place place = {0};
    uint32_t seen = 0u;
    CHECK(test, wait_edge_run(wait_edge_look_conn, want.offset, want.limit, &reply));
    if (want.seen == 0u) {
        CHECK(test, !wait_edge_open_data(test, &reply, &data));
        return;
    }
    CHECK(test, wait_edge_open_data(test, &reply, &data));
    while (rows_data_next(&data, &place)) seen += 1u;
    CHECK_EQ_U64(test, seen, want.seen);
    CHECK_EQ_U64(test, rows_data_rest(&data, (rows_place){0u, reply.tail_bytes}, POSTING_COLUMNS_SHAPE_WAITING), want.rest);
}

static void t_waiting_edge_paging_and_limit_ignored(ctest_t *test) {
    wait_edge_reply reply;
    rows_data data;
    wait_edge_cursor cursor = {.data = &data};
    CHECK(test, posting_view_wait_kit_open(&wait_edge_bench));
    wait_edge_check_count(test, (wait_edge_want){.offset = 0u, .limit = 1u, .seen = 0u, .rest = 0u});
    posting_view_wait_kit_post(1u, 1u, EDITORIAL_POST_DRAFT, POSTING_VIEW_WAIT_KIT_DAY);
    wait_edge_check_count(test, (wait_edge_want){.offset = 0u, .limit = 1u, .seen = 1u, .rest = 0u});
    for (uint32_t num = 2u; num <= 40u; num++) {
        posting_view_wait_kit_post(num, 1u, EDITORIAL_POST_DRAFT, POSTING_VIEW_WAIT_KIT_DAY);
    }
    wait_edge_check_count(test, (wait_edge_want){.offset = 0u, .limit = 1u, .seen = 40u, .rest = 0u});
    posting_view_wait_kit_post(41u, 1u, EDITORIAL_POST_DRAFT, POSTING_VIEW_WAIT_KIT_DAY);
    wait_edge_check_count(test, (wait_edge_want){.offset = 0u, .limit = 1u, .seen = 40u, .rest = 1u});
    CHECK(test, wait_edge_run(wait_edge_look_conn, 40u, 16u, &reply));
    CHECK(test, wait_edge_open_data(test, &reply, &data));
    CHECK(test, rows_data_next(&data, &cursor.place));
    wait_edge_expect_cell(test, &cursor, "id", "10000000000000000000000000000029");
    CHECK(test, !rows_data_next(&data, &cursor.place));
    wait_edge_check_count(test, (wait_edge_want){.offset = 41u, .limit = 16u, .seen = 0u, .rest = 0u});
    wait_edge_check_count(test, (wait_edge_want){.offset = 99u, .limit = 16u, .seen = 0u, .rest = 0u});
}

static void wait_edge_check_unchanged(ctest_t *test, const wait_edge_reply *reply) {
    CHECK(test, !wait_edge_bytes_have(reply->tail, reply->tail_bytes, "drafts_soon"));
    CHECK(test, !wait_edge_bytes_have(reply->tail, reply->tail_bytes, "not_seen_online"));
    CHECK(test, memcmp(wait_edge_before_posts, posting_view_bench_posts(), sizeof wait_edge_before_posts) == 0);
    CHECK(test, memcmp(wait_edge_before_pubs, posting_view_bench_pubs(), sizeof wait_edge_before_pubs) == 0);
    CHECK(test, memcmp(wait_edge_before_alerts, posting_view_bench_alerts(), sizeof wait_edge_before_alerts) == 0);
}

static void t_waiting_edge_multi_group_and_state_unchanged(ctest_t *test) {
    wait_edge_reply reply;
    rows_data data;
    wait_edge_cursor cursor = {.data = &data};
    CHECK(test, posting_view_wait_kit_open(&wait_edge_bench));
    posting_view_wait_kit_text_row(1u, POSTING_VIEW_GROUP_PICTURES);
    posting_view_wait_kit_text_row(2u, POSTING_VIEW_GROUP_STALE);
    posting_view_wait_kit_text_row(3u, POSTING_VIEW_GROUP_BEGUN);
    memcpy(wait_edge_before_posts, posting_view_bench_posts(), sizeof wait_edge_before_posts);
    memcpy(wait_edge_before_pubs, posting_view_bench_pubs(), sizeof wait_edge_before_pubs);
    memcpy(wait_edge_before_alerts, posting_view_bench_alerts(), sizeof wait_edge_before_alerts);
    CHECK(test, wait_edge_run(wait_edge_look_conn, 0u, 16u, &reply));
    CHECK(test, wait_edge_open_data(test, &reply, &data));
    wait_edge_check_unchanged(test, &reply);
    CHECK(test, rows_data_next(&data, &cursor.place));
    wait_edge_expect_cell(test, &cursor, "state", "needs_a_yes");
    CHECK(test, rows_data_next(&data, &cursor.place));
    wait_edge_expect_cell(test, &cursor, "state", "text_is_old");
    CHECK(test, rows_data_next(&data, &cursor.place));
    wait_edge_expect_cell(test, &cursor, "state", "has_begun");
    CHECK(test, !rows_data_next(&data, &cursor.place));
    CHECK(test, wait_edge_run(wait_edge_text_conn, 0u, 16u, &reply));
    CHECK(test, strstr(wait_edge_bench.rendered, "waiting: 3\n") == wait_edge_bench.rendered);
}

static void wait_edge_check_missing_pub(ctest_t *test, const rows_data *data, rows_place *place) {
    wait_edge_cursor cursor = {.data = data};
    CHECK(test, rows_data_next(data, place));
    cursor.place = *place;
    wait_edge_expect_cell(test, &cursor, "id", "30000000000000000000000000000002");
    wait_edge_expect_cell(test, &cursor, "post", NULL);
    wait_edge_expect_cell(test, &cursor, "open", NULL);
    wait_edge_expect_cell(test, &cursor, "title", NULL);
    wait_edge_expect_cell(test, &cursor, "night", NULL);
    wait_edge_expect_cell(test, &cursor, "lang", NULL);
    wait_edge_expect_cell(test, &cursor, "beginning", NULL);
    CHECK(test, !rows_data_next(data, place));
}

static void t_waiting_edge_missing_entities(ctest_t *test) {
    wait_edge_reply reply;
    rows_data data;
    wait_edge_cursor cursor = {.data = &data};
    CHECK(test, posting_view_wait_kit_open(&wait_edge_bench));
    posting_view_wait_kit_channel(1u, "news", 1u, 0u);
    posting_view_wait_kit_post(1u, 1u, EDITORIAL_POST_DRAFT, POSTING_VIEW_WAIT_KIT_DAY);
    posting_view_bench_posts()->entries[0].event_start_utc = 0;
    posting_view_wait_kit_pub(2u, 1u, EDITORIAL_PUB_UNKNOWN_STATE, 0u);
    posting_view_wait_kit_pub(3u, 1u, EDITORIAL_PUB_FAILED_STATE, 0u);
    posting_view_bench_drafting()->channels[0].used = 0u;
    posting_view_bench_posts()->entries[0].image_count = 1u;
    memcpy(posting_view_bench_posts()->entries[0].images, "poster", 6u);
    posting_view_bench_pubs()->records[1].state = 0u;
    CHECK(test, wait_edge_run(wait_edge_look_conn, 0u, 16u, &reply));
    CHECK(test, wait_edge_open_data(test, &reply, &data));
    CHECK(test, rows_data_next(&data, &cursor.place));
    wait_edge_expect_cell(test, &cursor, "id", "10000000000000000000000000000001");
    wait_edge_expect_cell(test, &cursor, "night", NULL);
    wait_edge_expect_cell(test, &cursor, "title", "(event not known)");
    wait_edge_expect_cell(test, &cursor, "channel", "Channel 1");
    wait_edge_expect_cell(test, &cursor, "picture", NULL);
    wait_edge_expect_cell(test, &cursor, "picture_state", "2");
    wait_edge_check_missing_pub(test, &data, &cursor.place);
}

static void wait_edge_seed_hostile_text(void) {
    posting_view_wait_kit_channel(1u, "my\tchan", 1u, 0u);
    posting_view_wait_kit_event(1u, POSTING_VIEW_WAIT_KIT_DAY, " do=x reason=y\x01\x7f");
    posting_view_wait_kit_post(1u, 1u, EDITORIAL_POST_DRAFT, POSTING_VIEW_WAIT_KIT_DAY);
    for (size_t offset = 0u; offset < sizeof wait_edge_cyrillic; offset += 2u) {
        wait_edge_cyrillic[offset] = (char)0xD0;
        wait_edge_cyrillic[offset + 1u] = (char)0x94;
    }
    posting_view_bench_posts()->entries[0].text_bytes = WAIT_EDGE_CYRILLIC_LEN;
    memcpy(posting_view_bench_posts()->texts[0], wait_edge_cyrillic, WAIT_EDGE_CYRILLIC_LEN);
}

static void t_waiting_edge_hostile_and_no_destination(ctest_t *test) {
    wait_edge_reply reply;
    rows_data data;
    wait_edge_cursor cursor = {.data = &data};
    posting_content_state *content = posting_view_bench_content();
    static const char fake_dest[] = "-1009876543210";
    posting_route_ids place_ids = {.present = 1u, .count = 1u, .channel = 1u,
                                   .items = {{.kind = EDITORIAL_ROUTE_ID_CHAT, .len = 14u}}};
    CHECK(test, posting_view_wait_kit_open(&wait_edge_bench));
    memcpy(place_ids.items[0].value, fake_dest, 14u);
    CHECK(test, posting_route_take_ids(&content->places, &place_ids));
    wait_edge_seed_hostile_text();
    CHECK(test, wait_edge_run(wait_edge_look_conn, 0u, 16u, &reply));
    CHECK(test, wait_edge_open_data(test, &reply, &data));
    CHECK(test, !wait_edge_bytes_have(reply.tail, reply.tail_bytes, fake_dest));
    CHECK(test, rows_data_next(&data, &cursor.place));
    wait_edge_expect_cell(test, &cursor, "title", " do=x reason=y\x01\x7f");
    wait_edge_expect_cell(test, &cursor, "channel", "My chan");
    wait_edge_expect_cell(test, &cursor, "needs",
                          "the server's list of posts is full and does not hold this one, so Simple can neither send it"
                          " nor change or delete it. If it is online, correct or delete it there by hand.");
    wait_edge_expect_cell(test, &cursor, "step", "If it is online, correct or delete it there by hand.");
    CHECK_EQ_U64(test, wait_edge_cell(&data, cursor.place, "beginning").len, 243u);
    CHECK_EQ_I64(test, (int64_t)wait_edge_cell(&data, cursor.place, "night").len, 5);
}

static void wait_edge_seed_approvable_draft(ctest_t *test, uint32_t num) {
    posting_content_state *content = posting_view_bench_content();
    posts_entry *entry;
    wait_edge_draft_fact = (editorial_post_drafted){
        .event_start_utc = POSTING_VIEW_WAIT_KIT_NOW + POSTING_VIEW_WAIT_KIT_DAY,
        .revision = 1u, .text_bytes = 9u, .channel = 1u, .brand = 1u, .lang = {'e', 'n'}};
    posting_view_wait_kit_event(num, POSTING_VIEW_WAIT_KIT_DAY, "Event title for forty row test 0123456789abcdef012345");
    posting_view_bench_content()->events[num % POSTING_CONTENT_EVENTS_CAP].brand = 1u;
    posting_view_wait_kit_post(num, 1u, EDITORIAL_POST_DRAFT, POSTING_VIEW_WAIT_KIT_DAY);
    entry = &posting_view_bench_posts()->entries[num - 1u];
    memcpy(wait_edge_draft_fact.post_id, entry->post_id, EDITORIAL_ID_BYTES);
    memcpy(wait_edge_draft_fact.event_id, entry->event_id, EDITORIAL_ID_BYTES);
    CHECK(test, posting_content_kit_event(content, wait_edge_draft_fact.event_id, wait_edge_draft_fact.event_start_utc));
    CHECK(test, posting_content_kit_post(content, &wait_edge_draft_fact, "Post body"));
    CHECK(test, posts_post_content_hash(posting_view_bench_posts(), entry->post_id, entry->content_hash));
}

static void wait_edge_check_full_page(ctest_t *test, const wait_edge_reply *reply) {
    rows_data data;
    wait_edge_cursor cursor = {.data = &data};
    uint32_t seen = 0u;
    CHECK(test, reply->tail_bytes > 0u && reply->tail_bytes <= 65488u);
    CHECK(test, wait_edge_open_data(test, reply, &data));
    while (rows_data_next(&data, &cursor.place)) {
        if (seen == 0u) wait_edge_expect_cell(test, &cursor, "can_approve", "1");
        seen += 1u;
    }
    CHECK_EQ_U64(test, seen, 40u);
    CHECK_EQ_U64(test, rows_data_rest(&data, (rows_place){0u, reply->tail_bytes}, POSTING_COLUMNS_SHAPE_WAITING), 0u);
}

static void t_waiting_edge_approvable_and_40_full(ctest_t *test) {
    posting_content_state *content = posting_view_bench_content();
    wait_edge_reply reply;
    CHECK(test, posting_view_wait_kit_open(&wait_edge_bench));
    content->has_zone = 1u;
    CHECK(test, posting_content_kit_rule(content, 1u, "en"));
    memset(&wait_edge_place_ids, 0, sizeof wait_edge_place_ids);
    wait_edge_place_ids.present = 1u;
    wait_edge_place_ids.count = 1u;
    wait_edge_place_ids.channel = 1u;
    wait_edge_place_ids.items[0].kind = EDITORIAL_ROUTE_ID_CHAT;
    wait_edge_place_ids.items[0].len = 14u;
    memcpy(wait_edge_place_ids.items[0].value, "-1001234567890", 14u);
    CHECK(test, posting_route_take_ids(&content->places, &wait_edge_place_ids));
    posting_view_wait_kit_channel(1u, "news", 1u, 0u);
    for (uint32_t num = 1u; num <= 40u; num++) wait_edge_seed_approvable_draft(test, num);
    CHECK(test, wait_edge_run(wait_edge_look_conn, 0u, 16u, &reply));
    wait_edge_check_full_page(test, &reply);
}

static bool wait_edge_ask_can_approve(const posts_entry *entry) {
    posting_ask_facts facts = {
        .posts = posting_view_bench_posts(), .pubs = posting_view_bench_pubs(),
        .drafting = posting_view_bench_drafting(), .rules = posting_view_bench_rules(),
        .content = posting_view_bench_content(), .schedule = posting_view_bench_schedule(),
        .week_batch = posting_view_bench_week_batch(), .follow = posting_view_bench_follow(),
        .marks = posting_view_bench_marks(), .alerts = posting_view_bench_alerts()};
    const posting_ask_outlook *after = posting_ask_after_approve(&facts, &wait_edge_judge, entry,
                                                                 POSTING_VIEW_BENCH_BASE_US);
    uint8_t hash[EDITORIAL_HASH_BYTES];
    if (after->post.will.kind == APPROVAL_WORDS_NOT_ASKED || after->post.will.kind == APPROVAL_WORDS_CANNOT) {
        return false;
    }
    if (!approval_words_sheet_hash(&after->post, &wait_edge_judge.approval, hash)) return false;
    return approval_words_sheet_why(&after->post, &wait_edge_judge.approval, hash) == POSTING_REASON_OK;
}

static void wait_edge_seed_one_approvable(ctest_t *test) {
    posting_content_state *content = posting_view_bench_content();
    CHECK(test, posting_view_wait_kit_open(&wait_edge_bench));
    content->has_zone = 1u;
    CHECK(test, posting_content_kit_rule(content, 1u, "en"));
    memset(&wait_edge_place_ids, 0, sizeof wait_edge_place_ids);
    wait_edge_place_ids.present = 1u;
    wait_edge_place_ids.count = 1u;
    wait_edge_place_ids.channel = 1u;
    wait_edge_place_ids.items[0].kind = EDITORIAL_ROUTE_ID_CHAT;
    wait_edge_place_ids.items[0].len = 14u;
    memcpy(wait_edge_place_ids.items[0].value, "-1001234567890", 14u);
    CHECK(test, posting_route_take_ids(&content->places, &wait_edge_place_ids));
    posting_view_wait_kit_channel(1u, "news", 1u, 0u);
    posting_event_times_tick(&content->times, POSTING_VIEW_BENCH_BASE_US);
    wait_edge_seed_approvable_draft(test, 1u);
}

static void wait_edge_check_approve(ctest_t *test, const char *want_cell, bool want_ask) {
    wait_edge_reply reply;
    rows_data data;
    wait_edge_cursor cursor = {.data = &data};
    bool ask_ok = wait_edge_ask_can_approve(&posting_view_bench_posts()->entries[0]);
    CHECK(test, ask_ok == want_ask);
    CHECK(test, wait_edge_run(wait_edge_look_conn, 0u, 16u, &reply));
    CHECK(test, wait_edge_open_data(test, &reply, &data));
    CHECK(test, rows_data_next(&data, &cursor.place));
    wait_edge_expect_cell(test, &cursor, "can_approve", want_cell);
    CHECK(test, !rows_data_next(&data, &cursor.place));
}

static void wait_edge_set_begun(ctest_t *test) {
    posting_content_state *content = posting_view_bench_content();
    posts_entry *entry = &posting_view_bench_posts()->entries[0];
    int64_t begun_utc = POSTING_VIEW_WAIT_KIT_NOW - 60;
    content->events[1].start_utc = begun_utc;
    content->events[1].end_utc = begun_utc + 3600;
    content->posts[0].event_start_utc = begun_utc;
    entry->event_start_utc = begun_utc;
    CHECK(test, posts_post_content_hash(posting_view_bench_posts(), entry->post_id, entry->content_hash));
}

static void wait_edge_set_blank_text(ctest_t *test) {
    posts_state *posts = posting_view_bench_posts();
    posting_content_state *content = posting_view_bench_content();
    posts->entries[0].text_bytes = 3u;
    memcpy(posts->texts[0], "   ", 3u);
    content->posts[0].text_bytes = 3u;
    memcpy(content->posts[0].text, "   ", 3u);
    CHECK(test, posts_post_content_hash(posts, posts->entries[0].post_id, posts->entries[0].content_hash));
}

static void t_waiting_edge_can_approve_refusals(ctest_t *test) {
    wait_edge_seed_one_approvable(test);
    wait_edge_check_approve(test, "1", true);
    posting_view_bench_content()->channels[0].desc.image_min = 1u;
    wait_edge_check_approve(test, "0", false);
    wait_edge_seed_one_approvable(test);
    posting_view_bench_content()->events[1].status = 4u;
    wait_edge_check_approve(test, "0", false);
    wait_edge_seed_one_approvable(test);
    posting_view_bench_content()->events[1].status = POSTING_CONTENT_STATUS_CANCELLED;
    wait_edge_check_approve(test, "0", false);
    wait_edge_seed_one_approvable(test);
    posting_view_bench_content()->events[1].used = 0u;
    wait_edge_check_approve(test, "0", false);
}

static void wait_edge_check_closed_approve(ctest_t *test) {
    wait_edge_reply reply;
    CHECK(test, !wait_edge_ask_can_approve(&posting_view_bench_posts()->entries[0]));
    CHECK(test, wait_edge_run(wait_edge_look_conn, 0u, 16u, &reply));
    CHECK_EQ_U64(test, reply.events, 1u);
    CHECK_EQ_U64(test, reply.fixed.is_error, 0u);
    CHECK_EQ_U64(test, reply.tail_bytes, 0u);
}

static void wait_edge_check_no_destination(ctest_t *test) {
    memset(&posting_view_bench_content()->places.channel_route_ids[0], 0,
           sizeof posting_view_bench_content()->places.channel_route_ids[0]);
    wait_edge_check_approve(test, "1", true);
    CHECK(test, (wait_edge_judge.after.post.will.waits & APPROVAL_WORDS_WAITS_PLACE) != 0u);
}

static void t_waiting_edge_can_approve_more_refusals(ctest_t *test) {
    wait_edge_seed_one_approvable(test);
    wait_edge_set_begun(test);
    wait_edge_check_closed_approve(test);
    wait_edge_seed_one_approvable(test);
    wait_edge_check_no_destination(test);
    wait_edge_seed_one_approvable(test);
    memset(posting_view_bench_content()->places.routes, 0,
           sizeof posting_view_bench_content()->places.routes);
    wait_edge_check_approve(test, "0", false);
    wait_edge_seed_one_approvable(test);
    wait_edge_set_blank_text(test);
    wait_edge_check_approve(test, "0", false);
}

static void t_waiting_edge_refusal_has_no_words(ctest_t *test) {
    editorial_posting_answered answer = {.call = {.ticket = {.conn = wait_edge_look_conn, .person = 1u, .caller = 1u},
                                                  .address = {.system = 1u, .slot = 1u}},
                                         .action = POSTING_TOOL_WAITING,
                                         .outcome = 2u,
                                         .reason = 1u};
    ev_head head;
    const unsigned char *payload = NULL;
    call_reply reply;
    CHECK(test, posting_view_wait_kit_open(&wait_edge_bench));
    CHECK_EQ_U64(test, posting_view_bench_render(&wait_edge_bench, &answer, NULL, 0u), EVTEST_OK);
    CHECK_EQ_U64(test, posting_view_bench_count(&wait_edge_bench, EDITORIAL_CALL_REPLY), 1u);
    CHECK_EQ_U64(test, posting_view_bench_count(&wait_edge_bench, EDITORIAL_IO_BLOB_PART), 0u);
    CHECK(test, evtest_output(&wait_edge_bench.kit.bench, 0u, &head, &payload));
    CHECK_EQ_U64(test, head.len, CALL_REPLY_BYTES);
    memcpy(&reply, payload, sizeof reply);
    CHECK_EQ_U64(test, reply.is_error, 1u);
    CHECK_EQ_U64(test, reply.bytes, 0u);
}

CTEST_SUITE("posting_view_waiting_edge",
            {"paging_and_limit_ignored", t_waiting_edge_paging_and_limit_ignored},
            {"multi_group_and_state_unchanged", t_waiting_edge_multi_group_and_state_unchanged},
            {"missing_entities", t_waiting_edge_missing_entities},
            {"hostile_and_no_destination", t_waiting_edge_hostile_and_no_destination},
            {"approvable_and_40_full", t_waiting_edge_approvable_and_40_full},
            {"can_approve_refusals", t_waiting_edge_can_approve_refusals},
            {"can_approve_more_refusals", t_waiting_edge_can_approve_more_refusals},
            {"refusal_has_no_words", t_waiting_edge_refusal_has_no_words})
