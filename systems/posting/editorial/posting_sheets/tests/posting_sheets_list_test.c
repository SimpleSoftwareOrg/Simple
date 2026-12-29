#include <string.h>

#include "systems/posting/editorial/posting_sheets/tests/posting_sheets_kit.h"
#include "systems/posting/editorial/posting_view/posting_view_sheets.h"
#include "systems/posting/editorial/posting_view/tests/posting_view_waiting_kit.h"

enum { LIST_ALL = 40, LIST_DRAFTS = 12, LIST_PAGE = 5 };

static posting_view_bench list_bench;
static posting_sheets_kit_pair list_pair;

static void list_same(ctest_t *test, uint32_t least) {
    posting_sheets_kit_list(&list_pair, NULL, LIST_ALL);
    CHECK_EQ_U64(test, list_pair.visits, 1u);
    CHECK(test, posting_sheets_kit_same(test, &list_pair, &posting_sheets_kit_list_twin) >= least);
}

static uint64_t list_rest(const posting_sheets_kit_pair *pair) {
    rows_data data;
    if (!rows_data_open(&data, pair->sheet, pair->sheet_bytes, &posting_sheets_list_table)) return UINT64_MAX;
    return rows_data_rest(&data, (rows_place){0u, data.bytes}, POSTING_SHEETS_SHAPE_POST);
}

static void every_group_is_as_in_claude(ctest_t *test) {
    for (uint32_t group = POSTING_VIEW_GROUP_PICTURES; group < POSTING_VIEW_GROUPS; group++) {
        CHECK(test, posting_view_wait_kit_open(&list_bench));
        posting_view_wait_kit_text_row(1u, (uint8_t)group);
        posting_view_wait_kit_state_row(2u, (uint8_t)group);
        list_same(test, 0u);
    }
    for (uint32_t kind = POSTING_VIEW_WAIT_KIT_STOP_HALTED; kind <= POSTING_VIEW_WAIT_KIT_STOP_DISABLED; kind++) {
        CHECK(test, posting_view_wait_kit_open(&list_bench));
        posting_view_wait_kit_seed_stopped(1u, (posting_view_wait_kit_stop)kind);
        list_same(test, 1u);
    }
    for (uint32_t kind = POSTING_VIEW_WAIT_KIT_PLAN_TIME; kind <= POSTING_VIEW_WAIT_KIT_PLAN_NO_TIME; kind++) {
        CHECK(test, posting_view_wait_kit_open(&list_bench));
        posting_view_wait_kit_seed_plan((posting_view_wait_kit_plan)kind);
        list_same(test, 1u);
    }
}

static void empty_list_has_no_bytes(ctest_t *test) {
    CHECK(test, posting_view_wait_kit_open(&list_bench));
    posting_sheets_kit_list(&list_pair, NULL, LIST_PAGE);
    CHECK_EQ_U64(test, list_pair.visits, 1u);
    CHECK_EQ_U64(test, list_pair.sheet_bytes, 0u);
}

static void next_ones_follow(ctest_t *test) {
    static const uint32_t counts[] = {5u, 5u, 2u};
    static const uint64_t rests[] = {7u, 2u, 0u};
    uint8_t after[EDITORIAL_ID_BYTES];
    char open[38] = "post:";
    core_str_t cell;
    CHECK(test, posting_view_wait_kit_open(&list_bench));
    for (uint32_t number = 1u; number <= LIST_DRAFTS; number++) {
        posting_view_wait_kit_post(number, 1u, EDITORIAL_POST_DRAFT, (int64_t)number * POSTING_VIEW_WAIT_KIT_DAY);
    }
    for (uint32_t page = 0u; page < 3u; page++) {
        posting_sheets_kit_list(&list_pair, page == 0u ? NULL : after, LIST_PAGE);
        CHECK_EQ_U64(test, posting_sheets_kit_count(&list_pair, POSTING_SHEETS_SHAPE_POST), counts[page]);
        CHECK_EQ_U64(test, list_rest(&list_pair), rests[page]);
        posting_view_bench_id(after, 0x10u, page * LIST_PAGE + counts[page]);
        posting_view_bench_hex(after, sizeof after, open + 5);
        cell = posting_sheets_kit_cell(&list_pair, POSTING_SHEETS_SHAPE_POST, counts[page] - 1u, "to_post");
        CHECK_EQ_MEM(test, cell.ptr, cell.len, open, 37u);
    }
}

static void gather_only_the_first(const void *raw, const posting_order_key *item, posting_page_wait_row *row, posting_view_buf *words) {
    (void)raw;
    *row = (posting_page_wait_row){.has_post_id = 1u, .channel = 1u, .title = core_str_from_cstr("Quiz night"),
                                   .channel_name = core_str_from_cstr("Main")};
    row->post_id[0] = (uint8_t)(item->slot + 1u);
    if (item->slot != 0u) posting_view_buf_cstr(words, "a row of words that no part names, longer than the row before it");
    if (item->slot == 0u) {
        posting_view_buf_part_cstr(words, POSTING_PART_REASON, " reason=", "a picture is missing");
        posting_view_buf_part_cstr(words, POSTING_PART_DO, " do=", "add a picture");
    }
    posting_view_buf_part_end(words);
}

static void fill_gathered(rows *builder, const void *subject) {
    posting_sheets_fill_list(builder, subject, &posting_sheets_kit_viewer, POSTING_SHEETS_WAITING);
}

static void fill_gathered_claude(rows *builder, const void *subject) {
    posting_page_fill_wait(builder, subject);
}

static void a_row_keeps_no_words_of_the_row_before(ctest_t *test) {
    static char text[POSTING_PAGE_ROW_TEXT_BYTES], channel[POSTING_COLUMNS_CHANNEL_BYTES], beginning[POSTING_COLUMNS_BEGINNING_BYTES];
    static char moment[POSTING_PAGE_MOMENT_BYTES], lang[POSTING_PAGE_LANG_BYTES];
    static posting_route_address picture;
    static posting_parts parts;
    static const posting_order_key chosen[2] = {{.kind = POSTING_VIEW_ROW_POST, .slot = 0u}, {.kind = POSTING_VIEW_ROW_POST, .slot = 1u}};
    posting_page_room room = {.row_text = text, .row_text_cap = sizeof text, .channel = channel, .channel_cap = sizeof channel,
                              .beginning = beginning, .beginning_cap = sizeof beginning, .moment = moment, .moment_cap = sizeof moment,
                              .lang = lang, .picture = &picture, .parts = &parts};
    const posting_page_wait_source source = {.chosen = chosen, .room = &room, .gather = gather_only_the_first, .chosen_count = 2u, .total = 2u};
    posting_sheets_kit_write(&list_pair, &source, fill_gathered, fill_gathered_claude);
    CHECK(test, core_str_eq(posting_sheets_kit_cell(&list_pair, POSTING_SHEETS_SHAPE_POST, 0u, "said"), core_str_from_cstr("A picture is missing")));
    CHECK_EQ_U64(test, posting_sheets_kit_cell(&list_pair, POSTING_SHEETS_SHAPE_POST, 1u, "said").len, 0u);
}

static void list_pub_for_post(uint32_t pub_num, uint32_t post_num, uint8_t state, uint8_t reason) {
    publications_record *record;
    posting_view_wait_kit_pub(pub_num, 1u, state, reason);
    record = &posting_view_bench_pubs()->records[posting_view_bench_pubs()->count - 1u];
    posting_view_bench_id(record->post_id, 0x10u, post_num);
}

static bool list_look_is(uint32_t row, const char *what) {
    return core_str_eq(posting_sheets_kit_cell(&list_pair, POSTING_SHEETS_SHAPE_LOOK, row, "what"), core_str_from_cstr(what));
}

static void list_seed_started_event(uint32_t num) {
    posting_view_wait_kit_event(num, -3600, "Started show");
    posting_view_bench_content()->events[num % POSTING_CONTENT_EVENTS_CAP].end_utc = POSTING_VIEW_WAIT_KIT_NOW + 3600;
}

static void unknown_pub_beats_stale_post(ctest_t *test) {
    CHECK(test, posting_view_wait_kit_open(&list_bench));
    posting_view_wait_kit_post(1u, 1u, EDITORIAL_POST_STALE_STATE, POSTING_VIEW_WAIT_KIT_DAY);
    list_pub_for_post(1u, 1u, EDITORIAL_PUB_UNKNOWN_STATE, 0u);
    posting_sheets_kit_list(&list_pair, NULL, LIST_ALL);
    CHECK_EQ_U64(test, posting_sheets_kit_count(&list_pair, POSTING_SHEETS_SHAPE_POST), 1u);
    CHECK(test, core_str_eq(posting_sheets_kit_cell(&list_pair, POSTING_SHEETS_SHAPE_POST, 0u, "state"), core_str_from_cstr("not_sure")));
    CHECK(test, list_look_is(0u, "post"));
    CHECK_EQ_U64(test, list_rest(&list_pair), 0u);
}

static void failed_pub_loses_to_stale_post(ctest_t *test) {
    CHECK(test, posting_view_wait_kit_open(&list_bench));
    posting_view_wait_kit_post(1u, 1u, EDITORIAL_POST_STALE_STATE, POSTING_VIEW_WAIT_KIT_DAY);
    list_pub_for_post(1u, 1u, EDITORIAL_PUB_FAILED_STATE, 0u);
    posting_sheets_kit_list(&list_pair, NULL, LIST_ALL);
    CHECK_EQ_U64(test, posting_sheets_kit_count(&list_pair, POSTING_SHEETS_SHAPE_POST), 1u);
    CHECK(test, core_str_eq(posting_sheets_kit_cell(&list_pair, POSTING_SHEETS_SHAPE_POST, 0u, "state"), core_str_from_cstr("text_is_old")));
    CHECK_EQ_U64(test, list_rest(&list_pair), 0u);
}

static void begun_pub_loses_to_stale_post(ctest_t *test) {
    posting_content_pub *live;
    CHECK(test, posting_view_wait_kit_open(&list_bench));
    list_seed_started_event(1u);
    posting_view_wait_kit_post(1u, 1u, EDITORIAL_POST_STALE_STATE, -3600);
    posting_view_bench_posts()->entries[0].revision = 2u;
    list_pub_for_post(1u, 1u, EDITORIAL_PUB_LIVE_STATE, 0u);
    live = &posting_view_bench_content()->pubs[0];
    *live = (posting_content_pub){.used = 1u, .channel = 1u, .state = EDITORIAL_PUB_LIVE_STATE, .revision = 1u};
    posting_view_bench_id(live->post_id, 0x10u, 1u);
    posting_view_bench_id(live->pub_id, 0x30u, 1u);
    list_pub_for_post(2u, 1u, EDITORIAL_PUB_FAILED_STATE, 0u);
    posting_view_bench_pubs()->records[1].revision = 2u;
    posting_sheets_kit_list(&list_pair, NULL, LIST_ALL);
    CHECK_EQ_U64(test, posting_sheets_kit_count(&list_pair, POSTING_SHEETS_SHAPE_POST), 1u);
    CHECK(test, core_str_eq(posting_sheets_kit_cell(&list_pair, POSTING_SHEETS_SHAPE_POST, 0u, "state"), core_str_from_cstr("text_is_old")));
    CHECK_EQ_U64(test, list_rest(&list_pair), 0u);
}

static void live_deletion_waits_beats_draft_post(ctest_t *test) {
    CHECK(test, posting_view_wait_kit_open(&list_bench));
    posting_view_wait_kit_seed_leaving(1u, POSTING_VIEW_WAIT_KIT_LEAVE_OFF);
    posting_view_bench_posts()->entries[0].state = EDITORIAL_POST_DRAFT;
    posting_sheets_kit_list(&list_pair, NULL, LIST_ALL);
    CHECK_EQ_U64(test, posting_sheets_kit_count(&list_pair, POSTING_SHEETS_SHAPE_POST), 1u);
    CHECK(test, core_str_eq(posting_sheets_kit_cell(&list_pair, POSTING_SHEETS_SHAPE_POST, 0u, "state"), core_str_from_cstr("stopped")));
    CHECK_EQ_U64(test, list_rest(&list_pair), 0u);
}

static void manual_pack_beats_too_late_post(ctest_t *test) {
    CHECK(test, posting_view_wait_kit_open(&list_bench));
    list_seed_started_event(1u);
    posting_view_wait_kit_post(1u, 1u, EDITORIAL_POST_APPROVED_STATE, -3600);
    posting_view_bench_posts()->entries[0].revision = 2u;
    posting_view_bench_posts()->entries[0].wanted_revision = 2u;
    list_pub_for_post(1u, 1u, EDITORIAL_PUB_WAITS_PERSON_STATE, EDITORIAL_WAIT_MANUAL);
    posting_sheets_kit_list(&list_pair, NULL, LIST_ALL);
    CHECK_EQ_U64(test, posting_sheets_kit_count(&list_pair, POSTING_SHEETS_SHAPE_POST), 1u);
    CHECK(test, core_str_eq(posting_sheets_kit_cell(&list_pair, POSTING_SHEETS_SHAPE_POST, 0u, "state"), core_str_from_cstr("by_hand")));
    CHECK_EQ_U64(test, list_rest(&list_pair), 0u);
}

static void rest_counts_posts_not_doubles(ctest_t *test) {
    uint8_t after[EDITORIAL_ID_BYTES];
    char first_open[40] = {0};
    char second_open[40] = {0};
    core_str_t cell;
    CHECK(test, posting_view_wait_kit_open(&list_bench));
    posting_view_wait_kit_post(1u, 1u, EDITORIAL_POST_STALE_STATE, POSTING_VIEW_WAIT_KIT_DAY);
    list_pub_for_post(1u, 1u, EDITORIAL_PUB_UNKNOWN_STATE, 0u);
    list_pub_for_post(2u, 1u, EDITORIAL_PUB_FAILED_STATE, 0u);
    posting_view_wait_kit_post(2u, 1u, EDITORIAL_POST_DRAFT, 2 * POSTING_VIEW_WAIT_KIT_DAY);
    posting_view_wait_kit_post(3u, 1u, EDITORIAL_POST_DRAFT, 3 * POSTING_VIEW_WAIT_KIT_DAY);
    posting_sheets_kit_list(&list_pair, NULL, 2u);
    CHECK_EQ_U64(test, posting_sheets_kit_count(&list_pair, POSTING_SHEETS_SHAPE_POST), 2u);
    CHECK_EQ_U64(test, list_rest(&list_pair), 1u);
    cell = posting_sheets_kit_cell(&list_pair, POSTING_SHEETS_SHAPE_POST, 0u, "to_post");
    CHECK_EQ_U64(test, cell.len, 37u);
    if (cell.len == 37u) memcpy(first_open, cell.ptr, 37u);
    cell = posting_sheets_kit_cell(&list_pair, POSTING_SHEETS_SHAPE_POST, 1u, "to_post");
    CHECK_EQ_U64(test, cell.len, 37u);
    if (cell.len == 37u) memcpy(second_open, cell.ptr, 37u);
    CHECK(test, strcmp(first_open, second_open) != 0);
    posting_view_bench_id(after, 0x10u, 2u);
    posting_sheets_kit_list(&list_pair, after, 2u);
    CHECK_EQ_U64(test, posting_sheets_kit_count(&list_pair, POSTING_SHEETS_SHAPE_POST), 1u);
    CHECK_EQ_U64(test, list_rest(&list_pair), 0u);
    cell = posting_sheets_kit_cell(&list_pair, POSTING_SHEETS_SHAPE_POST, 0u, "to_post");
    CHECK(test, !core_str_eq(cell, core_str_from_cstr(first_open)) && !core_str_eq(cell, core_str_from_cstr(second_open)));
}

static void gather_with_dropped_warnings(const void *raw, const posting_order_key *item, posting_page_wait_row *row, posting_view_buf *words) {
    (void)raw;
    (void)words;
    *row = (posting_page_wait_row){.has_post_id = 1u, .channel = 1u, .title = core_str_from_cstr("Quiz night"),
                                   .channel_name = core_str_from_cstr("Main"),
                                   .group = POSTING_VIEW_GROUP_DRAFTS,
                                   .dropped_warnings = item->slot == 0u ? POSTING_PAGE_DROPPED_DOUBT : POSTING_PAGE_DROPPED_ONLINE};
    row->item_id[0] = (uint8_t)(item->slot + 1u);
    row->post_id[0] = (uint8_t)(item->slot + 1u);
}

static void dropped_doubt_and_online_are_kept_in_looks(ctest_t *test) {
    static char text[POSTING_PAGE_ROW_TEXT_BYTES], channel[POSTING_COLUMNS_CHANNEL_BYTES], beginning[POSTING_COLUMNS_BEGINNING_BYTES];
    static char moment[POSTING_PAGE_MOMENT_BYTES], lang[POSTING_PAGE_LANG_BYTES];
    static posting_route_address picture;
    static posting_parts parts;
    static const posting_order_key chosen[2] = {{.kind = POSTING_VIEW_ROW_POST, .slot = 0u}, {.kind = POSTING_VIEW_ROW_POST, .slot = 1u}};
    posting_page_room room = {.row_text = text, .row_text_cap = sizeof text, .channel = channel, .channel_cap = sizeof channel,
                              .beginning = beginning, .beginning_cap = sizeof beginning, .moment = moment, .moment_cap = sizeof moment,
                              .lang = lang, .picture = &picture, .parts = &parts};
    const posting_page_wait_source source = {.chosen = chosen, .room = &room, .gather = gather_with_dropped_warnings, .chosen_count = 2u, .total = 2u};
    posting_sheets_kit_write(&list_pair, &source, fill_gathered, fill_gathered_claude);
    CHECK(test, list_look_is(0u, "post"));
    CHECK(test, list_look_is(1u, "old_text"));
}

static void hostile_same_post_many_pubs(ctest_t *test) {
    CHECK(test, posting_view_wait_kit_open(&list_bench));
    posting_view_wait_kit_post(1u, 1u, EDITORIAL_POST_DRAFT, POSTING_VIEW_WAIT_KIT_DAY);
    for (uint32_t number = 1u; number <= 99u; number++) {
        list_pub_for_post(number, 1u, EDITORIAL_PUB_FAILED_STATE, 0u);
    }
    list_pub_for_post(100u, 1u, EDITORIAL_PUB_UNKNOWN_STATE, 0u);
    posting_view_wait_kit_post(2u, 1u, EDITORIAL_POST_DRAFT, 2 * POSTING_VIEW_WAIT_KIT_DAY);
    posting_view_wait_kit_post(3u, 1u, EDITORIAL_POST_DRAFT, 3 * POSTING_VIEW_WAIT_KIT_DAY);
    posting_sheets_kit_list(&list_pair, NULL, LIST_ALL);
    CHECK_EQ_U64(test, posting_sheets_kit_count(&list_pair, POSTING_SHEETS_SHAPE_POST), 3u);
    CHECK(test, core_str_eq(posting_sheets_kit_cell(&list_pair, POSTING_SHEETS_SHAPE_POST, 0u, "state"), core_str_from_cstr("not_sure")));
    CHECK_EQ_U64(test, list_rest(&list_pair), 0u);
}

static void left_post_not_double_counted_in_rest(ctest_t *test) {
    static posting_view_scratch left_scratch;
    posting_content_state *content = posting_view_bench_content();
    const posting_view_facts facts = {.posts = posting_view_bench_posts(), .pubs = posting_view_bench_pubs(),
                                      .drafting = posting_view_bench_drafting(), .alerts = posting_view_bench_alerts(),
                                      .marks = posting_view_bench_marks(), .content = content,
                                      .follow = posting_view_bench_follow(), .rules = posting_view_bench_rules(),
                                      .week_batch = posting_view_bench_week_batch(), .schedule = posting_view_bench_schedule(),
                                      .messages = posting_view_bench_state(), .now_utc = POSTING_VIEW_WAIT_KIT_NOW};
    const posting_sheets_viewer viewer = {.goes = {.content = content,
                                                   .held = {.alerts = facts.alerts, .channels = facts.pubs->channels, .now_utc = facts.now_utc}}};
    const posting_view_sheet_ask ask = {.facts = &facts, .scratch = &left_scratch, .rows = 1u};
    posting_sheets_page page = {.viewer = &viewer, .place = list_pair.sheet, .capacity = sizeof list_pair.sheet};
    CHECK(test, posting_view_wait_kit_open(&list_bench));
    posting_view_wait_kit_seed_leaving(1u, POSTING_VIEW_WAIT_KIT_LEAVE_OFF);
    posting_view_wait_kit_post(2u, 1u, EDITORIAL_POST_DRAFT, 2 * POSTING_VIEW_WAIT_KIT_DAY);
    content->posts[0] = (posting_content_post){.used = 1u, .channel = 1u, .state = EDITORIAL_POST_WITHDRAWN_STATE};
    posting_view_bench_id(content->posts[0].post_id, 0x10u, 1u);
    content->pubs[0] = (posting_content_pub){.used = 1u, .channel = 1u, .state = EDITORIAL_PUB_LIVE_STATE, .deletion = POSTING_BOOK_DELETION_RUNS};
    posting_view_bench_id(content->pubs[0].post_id, 0x10u, 1u);
    posting_view_bench_id(content->pubs[0].pub_id, 0x30u, 1u);
    CHECK(test, posting_view_collect_list(&ask, &page));
    list_pair.sheet_bytes = page.bytes;
    CHECK_EQ_U64(test, posting_sheets_kit_count(&list_pair, POSTING_SHEETS_SHAPE_POST), 2u);
    CHECK_EQ_U64(test, list_rest(&list_pair), 0u);
}

static uint32_t list_rows_with(const char *name, const char *words) {
    const uint32_t rows_there = posting_sheets_kit_count(&list_pair, POSTING_SHEETS_SHAPE_POST);
    uint32_t count = 0u;
    for (uint32_t row = 0u; row < rows_there; row++) {
        const core_str_t cell = posting_sheets_kit_cell(&list_pair, POSTING_SHEETS_SHAPE_POST, row, name);
        count += core_str_eq(cell, core_str_from_cstr(words)) ? 1u : 0u;
    }
    return count;
}

static uint32_t list_gathers;

static void gather_channels(const void *raw, const posting_order_key *item, posting_page_wait_row *row, posting_view_buf *words) {
    const bool two = raw != NULL;
    const char *chan = two && item->slot == 1u ? "Second" : "Main";
    (void)words;
    list_gathers += 1u;
    *row = (posting_page_wait_row){.has_post_id = 1u, .channel = 1u, .title = core_str_from_cstr("Quiz night"),
                                   .channel_name = core_str_from_cstr(chan)};
    row->post_id[0] = (uint8_t)(item->slot + 1u);
}

static uint8_t list_channel_of(const void *raw, const posting_order_key *item) {
    return raw != NULL && item->slot == 1u ? 2u : 1u;
}

static void channels_show_only_when_more_than_one(ctest_t *test) {
    static char text[POSTING_PAGE_ROW_TEXT_BYTES], channel[POSTING_COLUMNS_CHANNEL_BYTES], beginning[POSTING_COLUMNS_BEGINNING_BYTES];
    static char moment[POSTING_PAGE_MOMENT_BYTES], lang[POSTING_PAGE_LANG_BYTES];
    static posting_route_address picture;
    static posting_parts parts;
    static const posting_order_key chosen[2] = {{.kind = POSTING_VIEW_ROW_POST, .slot = 0u}, {.kind = POSTING_VIEW_ROW_POST, .slot = 1u}};
    posting_page_room room = {.row_text = text, .row_text_cap = sizeof text, .channel = channel, .channel_cap = sizeof channel,
                              .beginning = beginning, .beginning_cap = sizeof beginning, .moment = moment, .moment_cap = sizeof moment,
                              .lang = lang, .picture = &picture, .parts = &parts};
    const posting_page_wait_source one = {.chosen = chosen, .room = &room, .gather = gather_channels, .channel_of = list_channel_of,
                                          .chosen_count = 2u, .total = 2u};
    const posting_page_wait_source two = {.ctx = &one, .chosen = chosen, .room = &room, .gather = gather_channels, .channel_of = list_channel_of,
                                          .chosen_count = 2u, .total = 2u};
    posting_sheets_kit_write(&list_pair, &one, fill_gathered, fill_gathered_claude);
    CHECK_EQ_U64(test, list_rows_with("many_channels", "1"), 0u);
    posting_sheets_kit_write(&list_pair, &two, fill_gathered, fill_gathered_claude);
    CHECK_EQ_U64(test, list_rows_with("many_channels", "1"), 2u);
}

static void fill_nothing(rows *builder, const void *subject) {
    (void)builder;
    (void)subject;
}

static void every_row_is_built_once(ctest_t *test) {
    static char text[POSTING_PAGE_ROW_TEXT_BYTES], channel[POSTING_COLUMNS_CHANNEL_BYTES], beginning[POSTING_COLUMNS_BEGINNING_BYTES];
    static char moment[POSTING_PAGE_MOMENT_BYTES], lang[POSTING_PAGE_LANG_BYTES];
    static posting_route_address picture;
    static posting_parts parts;
    static const posting_order_key chosen[2] = {{.kind = POSTING_VIEW_ROW_POST, .slot = 0u}, {.kind = POSTING_VIEW_ROW_POST, .slot = 1u}};
    posting_page_room room = {.row_text = text, .row_text_cap = sizeof text, .channel = channel, .channel_cap = sizeof channel,
                              .beginning = beginning, .beginning_cap = sizeof beginning, .moment = moment, .moment_cap = sizeof moment,
                              .lang = lang, .picture = &picture, .parts = &parts};
    const posting_page_wait_source source = {.ctx = &room, .chosen = chosen, .room = &room, .gather = gather_channels,
                                             .channel_of = list_channel_of, .chosen_count = 2u, .total = 2u};
    list_gathers = 0u;
    posting_sheets_kit_write(&list_pair, &source, fill_gathered, fill_nothing);
    CHECK_EQ_U64(test, posting_sheets_kit_count(&list_pair, POSTING_SHEETS_SHAPE_POST), 2u);
    CHECK_EQ_U64(test, list_gathers, 2u);
}

CTEST_SUITE("posting_sheets_list",
            {"every_group_is_as_in_claude", every_group_is_as_in_claude},
            {"empty_list_has_no_bytes", empty_list_has_no_bytes},
            {"next_ones_follow", next_ones_follow},
            {"a_row_keeps_no_words_of_the_row_before", a_row_keeps_no_words_of_the_row_before},
            {"unknown_pub_beats_stale_post", unknown_pub_beats_stale_post},
            {"failed_pub_loses_to_stale_post", failed_pub_loses_to_stale_post},
            {"begun_pub_loses_to_stale_post", begun_pub_loses_to_stale_post},
            {"live_deletion_waits_beats_draft_post", live_deletion_waits_beats_draft_post},
            {"manual_pack_beats_too_late_post", manual_pack_beats_too_late_post},
            {"rest_counts_posts_not_doubles", rest_counts_posts_not_doubles},
            {"dropped_doubt_and_online_are_kept_in_looks", dropped_doubt_and_online_are_kept_in_looks},
            {"hostile_same_post_many_pubs", hostile_same_post_many_pubs},
            {"left_post_not_double_counted_in_rest", left_post_not_double_counted_in_rest},
            {"channels_show_only_when_more_than_one", channels_show_only_when_more_than_one},
            {"every_row_is_built_once", every_row_is_built_once})
