#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/editorial/posting_view/posting_view_sheets.h"
#include "systems/posting/editorial/posting_view/posting_view_visit.h"
#include "systems/posting/editorial/posting_view/tests/posting_view_a1_kit.h"
#include "systems/posting/editorial/posting_view/tests/posting_view_said_kit.h"
#include "systems/posting/editorial/posting_view/tests/posting_view_waiting_kit.h"

enum { PLANNED_ALL = 40, PLANNED_POSTS = 7 };

static posting_view_bench planned_bench;
static posting_view_scratch planned_scratch;
static posting_view_facts planned_facts;
static unsigned char planned_place[ROWS_TAIL_MAX];
static char planned_digits[ROWS_DIGITS_BYTES];
static uint32_t planned_seen;
static uint64_t planned_rest;

static void planned_read_facts(void) {
    planned_facts = (posting_view_facts){.posts = posting_view_bench_posts(), .pubs = posting_view_bench_pubs(),
                                         .drafting = posting_view_bench_drafting(), .alerts = posting_view_bench_alerts(),
                                         .marks = posting_view_bench_marks(), .content = posting_view_bench_content(),
                                         .follow = posting_view_bench_follow(), .rules = posting_view_bench_rules(),
                                         .week_batch = posting_view_bench_week_batch(), .schedule = posting_view_bench_schedule(),
                                         .messages = posting_view_bench_state(), .now_utc = POSTING_VIEW_SHOW_KIT_NOW};
}

typedef struct planned_kind {
    const rows_table *table;
    uint16_t shape;
} planned_kind;

static uint32_t planned_list(ctest_t *test, posting_view_sheet_ask ask, char first[EDITORIAL_ID_BYTES * 2 + 1]) {
    posting_sheets_page page = {.place = planned_place, .capacity = sizeof planned_place};
    rows_data data;
    rows_place place = {0};
    const planned_kind kinds[] = {{&posting_sheets_waiting_table, POSTING_SHEETS_SHAPE_WAITING},
                                  {&posting_sheets_planned_table, POSTING_SHEETS_SHAPE_PLANNED},
                                  {&posting_sheets_not_sent_table, POSTING_SHEETS_SHAPE_NOT_SENT}};
    uint32_t count = 0u;
    planned_read_facts();
    ask.facts = &planned_facts;
    ask.scratch = &planned_scratch;
    CHECK(test, posting_view_collect_list(&ask, &page));
    CHECK(test, rows_data_open(&data, page.place, page.bytes, kinds[ask.list].table));
    while (rows_data_next(&data, &place)) {
        const core_str_t item = rows_data_text(&data, place, core_str_from_cstr("id"), planned_digits);
        if (count == 0u && item.len == EDITORIAL_ID_BYTES * 2u) memcpy(first, item.ptr, item.len);
        count += 1u;
    }
    planned_rest = rows_data_rest(&data, (rows_place){0u, data.bytes}, kinds[ask.list].shape);
    return count;
}

static bool planned_may_be_in_no_list(core_str_t state) {
    static const char *const words[] = {"posted", "taken_back", "being_sent", "gone"};
    for (uint32_t index = 0u; index < sizeof words / sizeof words[0]; index++) {
        if (core_str_eq(state, core_str_from_cstr(words[index]))) return true;
    }
    return false;
}

static bool planned_in_one_list(uint32_t waits, uint32_t others) {
    return waits == 0u ? others <= 1u : others == 0u;
}

static void planned_check_one(ctest_t *test, uint32_t kind, uint32_t change) {
    char first[EDITORIAL_ID_BYTES * 2 + 1] = {0};
    rows_data data;
    rows_place place;
    core_str_t state;
    uint32_t waits;
    uint32_t goes;
    uint32_t unsent;
    a1_kit_seed_kind(&planned_bench, kind);
    if (change < VIEW_SAID_CHANGE_COUNT) view_said_kit_apply(change);
    waits = planned_list(test, (posting_view_sheet_ask){.rows = PLANNED_ALL}, first);
    goes = planned_list(test, (posting_view_sheet_ask){.rows = PLANNED_ALL, .list = POSTING_VIEW_LIST_PLANNED}, first);
    unsent = planned_list(test, (posting_view_sheet_ask){.rows = PLANNED_ALL, .list = POSTING_VIEW_LIST_NOT_SENT}, first);
    if (!a1_kit_open_show(&planned_bench, &data, &place)) return;
    state = rows_data_text(&data, place, core_str_from_cstr("state"), planned_digits);
    CHECK(test, planned_in_one_list(waits, goes + unsent) || kind == SHOW_KIT_PUBS_17);
    CHECK_EQ_U64(test, goes, core_str_eq(state, core_str_from_cstr("planned")) ? 1u : 0u);
    if (waits + goes + unsent > 0u || planned_may_be_in_no_list(state)) state.len = 0u;
    if (change != VIEW_SAID_CHANGE_EVENT_BEGUN) CHECK_EQ_MEM(test, state.ptr, state.len, "", 0u);
    planned_seen += 1u;
}

static void planned_check_kinds(ctest_t *test, uint32_t kind) {
    CHECK(test, a1_kit_open(&planned_bench));
    for (uint32_t change = 0u; change <= VIEW_SAID_CHANGE_COUNT; change++) {
        planned_check_one(test, kind, change);
        if (kind + 1u < A1_KIND_COUNT) planned_check_one(test, kind + 1u, change);
    }
    CHECK(test, planned_seen >= 30u);
}

static void next_one_stands_first(ctest_t *test) {
    static const int64_t hours[PLANNED_POSTS] = {9, 3, 5, 1, 8, 2, 4};
    char first[EDITORIAL_ID_BYTES * 2 + 1] = {0};
    char want[EDITORIAL_ID_BYTES * 2 + 1] = {0};
    CHECK(test, posting_view_wait_kit_open(&planned_bench));
    for (uint32_t number = 1u; number <= PLANNED_POSTS; number++) {
        posts_entry *entry;
        posting_view_wait_kit_post(number, 1u, EDITORIAL_POST_SCHEDULED_STATE, POSTING_VIEW_WAIT_KIT_DAY);
        entry = &posting_view_bench_posts()->entries[posting_view_bench_posts()->count - 1u];
        entry->due_utc = POSTING_VIEW_WAIT_KIT_NOW + hours[number - 1u] * 3600;
    }
    CHECK_EQ_U64(test, planned_list(test, (posting_view_sheet_ask){.rows = 5u, .list = POSTING_VIEW_LIST_PLANNED}, first), 5u);
    CHECK_EQ_U64(test, planned_rest, PLANNED_POSTS - 5u);
    posting_view_bench_hex(posting_view_bench_posts()->entries[3].post_id, EDITORIAL_ID_BYTES, want);
    CHECK_EQ_STR(test, first, want);
    posting_view_bench_hex(posting_view_bench_posts()->entries[4].post_id, EDITORIAL_ID_BYTES, want);
    CHECK_EQ_U64(test, planned_list(test, (posting_view_sheet_ask){.rows = 5u, .list = POSTING_VIEW_LIST_PLANNED, .item = {want, 32u}}, first), 1u);
    posting_view_bench_hex(posting_view_bench_posts()->entries[0].post_id, EDITORIAL_ID_BYTES, want);
    CHECK_EQ_STR(test, first, want);
    CHECK_EQ_U64(test, planned_list(test, (posting_view_sheet_ask){.rows = 5u}, first), 0u);
}

static void planned_seed_not_sent(uint32_t number, int64_t hours) {
    posts_entry *entry;
    publications_record *rec;
    posting_view_wait_kit_post(number, 1u, EDITORIAL_POST_SCHEDULED_STATE, hours * 3600);
    entry = &posting_view_bench_posts()->entries[posting_view_bench_posts()->count - 1u];
    entry->due_utc = POSTING_VIEW_WAIT_KIT_NOW - 60;
    posting_view_wait_kit_pub(number, 1u, EDITORIAL_PUB_FAILED_STATE, 0u);
    rec = &posting_view_bench_pubs()->records[posting_view_bench_pubs()->count - 1u];
    rec->actor = EDITORIAL_PUB_ACTOR_PERSON;
    rec->revision = entry->revision;
    rec->due_utc = entry->due_utc;
    (void)posting_view_facts_pub_id(entry, rec->pub_id);
}

static void nearest_not_sent_stands_first(ctest_t *test) {
    static const int64_t hours[PLANNED_POSTS] = {9, 3, 5, 1, 8, 2, -4};
    const posting_view_sheet_ask ask = {.rows = 4u, .list = POSTING_VIEW_LIST_NOT_SENT};
    posting_view_sheet_ask next = ask;
    char first[EDITORIAL_ID_BYTES * 2 + 1] = {0};
    char want[EDITORIAL_ID_BYTES * 2 + 1] = {0};
    CHECK(test, posting_view_wait_kit_open(&planned_bench));
    for (uint32_t number = 1u; number <= PLANNED_POSTS; number++) planned_seed_not_sent(number, hours[number - 1u]);
    CHECK_EQ_U64(test, planned_list(test, ask, first), 4u);
    CHECK_EQ_U64(test, planned_rest, 2u);
    posting_view_bench_hex(posting_view_bench_posts()->entries[3].post_id, EDITORIAL_ID_BYTES, want);
    CHECK_EQ_STR(test, first, want);
    posting_view_bench_hex(posting_view_bench_posts()->entries[2].post_id, EDITORIAL_ID_BYTES, want);
    next.item = (core_str_t){want, 32u};
    CHECK_EQ_U64(test, planned_list(test, next, first), 2u);
    posting_view_bench_hex(posting_view_bench_posts()->entries[4].post_id, EDITORIAL_ID_BYTES, want);
    CHECK_EQ_STR(test, first, want);
    CHECK_EQ_U64(test, planned_list(test, (posting_view_sheet_ask){.rows = 5u, .list = POSTING_VIEW_LIST_PLANNED}, first), 0u);
    CHECK_EQ_U64(test, planned_list(test, (posting_view_sheet_ask){.rows = 5u}, first), 0u);
}

static void planned_tell(uint16_t kind, const void *event, uint32_t bytes) {
    const ev_head head = {.kind = kind, .len = bytes};
    (void)schedule_fold(posting_view_bench_schedule(), &head, event);
}

static void planned_tell_schedule(const posts_entry *entry) {
    editorial_post_approved approved = {.revision = entry->revision, .person = 1u};
    editorial_post_scheduled scheduled = {.due_utc = entry->due_utc, .revision = entry->revision, .channel = 1u};
    memcpy(approved.post_id, entry->post_id, EDITORIAL_ID_BYTES);
    memcpy(scheduled.post_id, entry->post_id, EDITORIAL_ID_BYTES);
    planned_tell(EDITORIAL_POST_APPROVED, &approved, sizeof approved);
    planned_tell(EDITORIAL_POST_SCHEDULED, &scheduled, sizeof scheduled);
}

static void planned_tell_missed(const posts_entry *entry) {
    editorial_post_missed missed = {.due_utc = entry->due_utc, .revision = entry->revision, .channel = 1u};
    memcpy(missed.post_id, entry->post_id, EDITORIAL_ID_BYTES);
    planned_tell(EDITORIAL_POST_MISSED, &missed, sizeof missed);
}

static void planned_tell_again(posts_entry *entry) {
    editorial_post_scheduled scheduled = {.due_utc = entry->due_utc + 3600, .revision = entry->revision, .channel = 1u};
    memcpy(scheduled.post_id, entry->post_id, EDITORIAL_ID_BYTES);
    entry->due_utc = scheduled.due_utc;
    planned_tell(EDITORIAL_POST_SCHEDULED, &scheduled, sizeof scheduled);
}

static void planned_tell_due(const posts_entry *entry) {
    editorial_pub_due due = {.revision = entry->revision, .channel = 1u, .mode = EDITORIAL_MODE_API};
    memcpy(due.post_id, entry->post_id, EDITORIAL_ID_BYTES);
    (void)posting_view_facts_pub_id(entry, due.pub_id);
    planned_tell(EDITORIAL_PUB_DUE, &due, sizeof due);
}

static bool planned_stands_in(ctest_t *test, uint8_t list) {
    char first[EDITORIAL_ID_BYTES * 2 + 1] = {0};
    const uint8_t other = list == POSTING_VIEW_LIST_PLANNED ? POSTING_VIEW_LIST_NOT_SENT : POSTING_VIEW_LIST_PLANNED;
    return planned_list(test, (posting_view_sheet_ask){.rows = 5u, .list = list}, first) == 1u &&
           planned_list(test, (posting_view_sheet_ask){.rows = 5u, .list = other}, first) == 0u;
}

static void with_a_new_time_it_is_planned(ctest_t *test) {
    posts_entry *entry;
    CHECK(test, posting_view_wait_kit_open(&planned_bench));
    planned_seed_not_sent(1u, 48);
    entry = &posting_view_bench_posts()->entries[0];
    schedule_init(posting_view_bench_schedule());
    planned_tell_schedule(entry);
    planned_tell_due(entry);
    CHECK(test, planned_stands_in(test, POSTING_VIEW_LIST_NOT_SENT));
    planned_tell_missed(entry);
    CHECK(test, planned_stands_in(test, POSTING_VIEW_LIST_NOT_SENT));
    planned_tell_again(entry);
    CHECK(test, planned_stands_in(test, POSTING_VIEW_LIST_PLANNED));
    planned_tell_missed(entry);
    CHECK(test, planned_stands_in(test, POSTING_VIEW_LIST_NOT_SENT));
    planned_tell_again(entry);
    CHECK(test, planned_stands_in(test, POSTING_VIEW_LIST_PLANNED));
    planned_tell_due(entry);
    CHECK(test, planned_stands_in(test, POSTING_VIEW_LIST_NOT_SENT));
}

static void in_one_list_or_none_00(ctest_t *test) { planned_check_kinds(test, 0u); }
static void in_one_list_or_none_02(ctest_t *test) { planned_check_kinds(test, 2u); }
static void in_one_list_or_none_04(ctest_t *test) { planned_check_kinds(test, 4u); }
static void in_one_list_or_none_06(ctest_t *test) { planned_check_kinds(test, 6u); }
static void in_one_list_or_none_08(ctest_t *test) { planned_check_kinds(test, 8u); }
static void in_one_list_or_none_10(ctest_t *test) { planned_check_kinds(test, 10u); }
static void in_one_list_or_none_12(ctest_t *test) { planned_check_kinds(test, 12u); }
static void in_one_list_or_none_14(ctest_t *test) { planned_check_kinds(test, 14u); }
static void in_one_list_or_none_16(ctest_t *test) { planned_check_kinds(test, 16u); }
static void in_one_list_or_none_18(ctest_t *test) { planned_check_kinds(test, 18u); }
static void in_one_list_or_none_20(ctest_t *test) { planned_check_kinds(test, 20u); }
static void in_one_list_or_none_22(ctest_t *test) { planned_check_kinds(test, 22u); }
static void in_one_list_or_none_24(ctest_t *test) { planned_check_kinds(test, 24u); }
static void in_one_list_or_none_26(ctest_t *test) { planned_check_kinds(test, 26u); }
static void in_one_list_or_none_28(ctest_t *test) { planned_check_kinds(test, 28u); }

CTEST_SUITE("posting_view_lists",
            {"next_one_stands_first", next_one_stands_first},
            {"nearest_not_sent_stands_first", nearest_not_sent_stands_first},
            {"with_a_new_time_it_is_planned", with_a_new_time_it_is_planned},
            {"in_one_list_or_none_00", in_one_list_or_none_00},
            {"in_one_list_or_none_02", in_one_list_or_none_02},
            {"in_one_list_or_none_04", in_one_list_or_none_04},
            {"in_one_list_or_none_06", in_one_list_or_none_06},
            {"in_one_list_or_none_08", in_one_list_or_none_08},
            {"in_one_list_or_none_10", in_one_list_or_none_10},
            {"in_one_list_or_none_12", in_one_list_or_none_12},
            {"in_one_list_or_none_14", in_one_list_or_none_14},
            {"in_one_list_or_none_16", in_one_list_or_none_16},
            {"in_one_list_or_none_18", in_one_list_or_none_18},
            {"in_one_list_or_none_20", in_one_list_or_none_20},
            {"in_one_list_or_none_22", in_one_list_or_none_22},
            {"in_one_list_or_none_24", in_one_list_or_none_24},
            {"in_one_list_or_none_26", in_one_list_or_none_26},
            {"in_one_list_or_none_28", in_one_list_or_none_28})
