#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/eutime/eutime.h"
#include "systems/posting/editorial/posting_page/posting_page.h"
#include "systems/posting/shared/posting_approval/posting_approval.h"
#include "systems/posting/shared/posting_content/tests/posting_content_kit.h"
#include "systems/posting/shared/posting_pictures/tests/posting_pictures_kit.h"

enum {
    PAGE_TEST_TAIL_ROOM = 65488,
    PAGE_TEST_ROW_MAX = 41
};

static posting_content_state page_test_content;
static posting_page_room page_test_room;
static char page_test_row_text[POSTING_PAGE_ROW_TEXT_BYTES];
static char page_test_channel[POSTING_COLUMNS_CHANNEL_BYTES];
static char page_test_beginning[POSTING_COLUMNS_BEGINNING_BYTES];
static char page_test_moment[POSTING_PAGE_MOMENT_BYTES];
static char page_test_lang[POSTING_PAGE_LANG_BYTES];
static posting_route_address page_test_picture;
static posting_parts page_test_parts;
static pictures_kit_list page_test_pics;
static posting_columns_waiting page_test_built;
static posting_pictures_held page_test_held;
static posting_order_key page_test_chosen[PAGE_TEST_ROW_MAX];
static unsigned char page_test_tail[PAGE_TEST_TAIL_ROOM];
static char page_test_digits[ROWS_DIGITS_BYTES];
static char page_test_long_reason[960];
static char page_test_long_step[960];
static char page_test_long_text[8192];

typedef struct page_test_budget_ctx {
    uint32_t count;
    uint32_t reserved;
} page_test_budget_ctx;

static void page_test_id(uint8_t out[EDITORIAL_ID_BYTES], uint8_t tag, uint32_t num) {
    memset(out, 0, EDITORIAL_ID_BYTES);
    out[0] = tag;
    out[15] = (uint8_t)(num & 0xFFu);
}

static core_str_t page_test_cell(const rows_data *data, rows_place place, const char *name) {
    return rows_data_text(data, place, core_str_from_cstr(name), page_test_digits);
}

static void page_test_reset(void) {
    memset(&page_test_content, 0, sizeof page_test_content);
    memset(&page_test_parts, 0, sizeof page_test_parts);
    page_test_room = (posting_page_room){
        .row_text = page_test_row_text, .row_text_cap = sizeof page_test_row_text,
        .channel = page_test_channel, .channel_cap = sizeof page_test_channel,
        .beginning = page_test_beginning, .beginning_cap = sizeof page_test_beginning,
        .moment = page_test_moment, .moment_cap = sizeof page_test_moment,
        .lang = page_test_lang, .picture = &page_test_picture, .parts = &page_test_parts};
}

static void page_test_night_boundary(ctest_t *test) {
    posting_page_wait_row input = {.has_post_id = 1u, .group = 2u, .base_offset_s = 0};
    posting_view_buf text_buf = {.data = page_test_row_text, .cap = sizeof page_test_row_text,
                                 .parts = &page_test_parts};
    int32_t day_2027_01_16 = 0;
    CHECK(test, eutime_day_from_text(core_str_from_cstr("2027-01-16"), &day_2027_01_16));
    page_test_reset();
    input.event_start_utc = eutime_local_to_utc(day_2027_01_16, 25199, 0);
    posting_page_build_wait(&input, &text_buf, &page_test_room, &page_test_built);
    CHECK_EQ_U64(test, page_test_built.item.has_night, 1u);
    CHECK_EQ_I64(test, page_test_built.item.night, (int64_t)(day_2027_01_16 - 1));
    input.event_start_utc = eutime_local_to_utc(day_2027_01_16, 25200, 0);
    posting_page_build_wait(&input, &text_buf, &page_test_room, &page_test_built);
    CHECK_EQ_I64(test, page_test_built.item.night, day_2027_01_16);
    input.event_start_utc = 0;
    posting_page_build_wait(&input, &text_buf, &page_test_room, &page_test_built);
    CHECK_EQ_U64(test, page_test_built.item.has_night, 0u);
}

static void page_test_check_moved_night(ctest_t *test, posting_page_wait_row *input,
                                        uint8_t has_night, int64_t want_night) {
    posting_view_buf text_buf = {.data = page_test_row_text, .cap = sizeof page_test_row_text,
                                 .parts = &page_test_parts};
    posting_page_build_wait(input, &text_buf, &page_test_room, &page_test_built);
    CHECK_EQ_U64(test, page_test_built.item.has_night, has_night);
    if (has_night != 0u) CHECK_EQ_I64(test, page_test_built.item.night, want_night);
}

static void page_test_moved_event_night(ctest_t *test) {
    uint8_t event_id[EDITORIAL_ID_BYTES];
    posting_page_wait_row input = {.content = &page_test_content, .event_id = event_id,
                                   .has_post_id = 1u, .group = 2u, .event_start_utc = 1800100800};
    page_test_reset();
    page_test_id(event_id, 0x20u, 1u);
    page_test_content.events[0] = (posting_content_event){.used = 1u, .has_core = 1u, .start_utc = 1800187200};
    memcpy(page_test_content.events[0].event_id, event_id, EDITORIAL_ID_BYTES);
    page_test_check_moved_night(test, &input, 1u, 20835);
    page_test_content.events[0].has_core = 0u;
    page_test_content.events[0].start_utc = 1800273600;
    page_test_check_moved_night(test, &input, 1u, 20834);
    page_test_content.events[0].used = 0u;
    page_test_check_moved_night(test, &input, 1u, 20834);
    input.event_start_utc = 0;
    page_test_check_moved_night(test, &input, 0u, 0);
}

static void page_test_seed_picture(ctest_t *test, const uint8_t event_id[EDITORIAL_ID_BYTES]) {
    posting_pictures_change change;
    page_test_content.has_image_base = 1u;
    memcpy(page_test_content.image_base, "https://img.example/", 20u);
    page_test_content.image_base_bytes = 20u;
    pictures_kit_start(&page_test_pics, event_id);
    pictures_kit_add(&page_test_pics, "poster", "https://img.example/a.jpg");
    change = pictures_kit_change(&page_test_pics);
    CHECK_EQ_U64(test, posting_pictures_set(&page_test_content.pictures, &change, &page_test_held), POSTING_PICTURES_OK);
}

static void page_test_picture_states(ctest_t *test) {
    uint8_t event_id[EDITORIAL_ID_BYTES] = {0};
    char names[EDITORIAL_IMAGE_NAME_BYTES] = "poster";
    posting_page_wait_row input = {.content = &page_test_content, .event_id = event_id,
                                   .has_post_id = 1u, .channel = 1u, .group = 2u,
                                   .image_count = 1u, .image_names = {names, sizeof names}};
    posting_view_buf text_buf = {.data = page_test_row_text, .cap = sizeof page_test_row_text,
                                 .parts = &page_test_parts};
    page_test_reset();
    memset(&page_test_held, 0, sizeof page_test_held);
    posting_approval_mark_no_event(event_id);
    event_id[15] = 1u;
    input.image_count = 0u;
    posting_page_build_wait(&input, &text_buf, &page_test_room, &page_test_built);
    CHECK_EQ_U64(test, page_test_built.item.picture_state, 0u);
    CHECK_EQ_U64(test, page_test_built.item.picture.len, 0u);
    input.image_count = 1u;
    posting_page_build_wait(&input, &text_buf, &page_test_room, &page_test_built);
    CHECK_EQ_U64(test, page_test_built.item.picture_state, 2u);
    CHECK_EQ_U64(test, page_test_built.item.picture.len, 0u);
    page_test_seed_picture(test, event_id);
    posting_page_build_wait(&input, &text_buf, &page_test_room, &page_test_built);
    CHECK_EQ_U64(test, page_test_built.item.picture_state, 1u);
    CHECK_EQ_U64(test, page_test_built.item.picture.len, 25u);
    CHECK(test, core_str_eq(page_test_built.item.picture, core_str_from_cstr("https://img.example/a.jpg")));
}

static void page_test_lang_test_leaves_and_fallbacks(ctest_t *test) {
    posting_page_wait_row input = {.content = &page_test_content, .has_post_id = 1u, .channel = 1u,
                                   .group = 2u, .lang = {'d', 'e'},
                                   .due_moment = {.utc = 1800003600, .year = 2027u, .month = 1u,
                                                  .day = 15u, .hour = 9u, .minute = 0u, .weekday = 4u,
                                                  .is_local = 1u}};
    posting_view_buf text_buf = {.data = page_test_row_text, .cap = sizeof page_test_row_text,
                                 .parts = &page_test_parts};
    page_test_reset();
    CHECK(test, posting_route_take_account(&page_test_content.places, 1u, EDITORIAL_ACCOUNT_TEST));
    posting_page_build_wait(&input, &text_buf, &page_test_room, &page_test_built);
    CHECK(test, core_str_eq(page_test_built.item.lang, core_str_from_cstr("DE")));
    CHECK_EQ_U64(test, page_test_built.item.test, 1u);
    CHECK_EQ_I64(test, page_test_built.item.leaves, 1800003600);
    CHECK(test, core_str_eq(page_test_built.item.leaves_words, core_str_from_cstr("Friday, 15 January 2027 at 09:00")));
    CHECK(test, core_str_eq(page_test_built.item.needs, core_str_from_cstr("Needs a look")));
    CHECK_EQ_U64(test, page_test_built.item.step.len, 0u);
    CHECK_EQ_U64(test, page_test_built.item.step_kind, 0u);
    input.lang[0] = '\0';
    input.lang[1] = '\0';
    posting_page_build_wait(&input, &text_buf, &page_test_room, &page_test_built);
    CHECK_EQ_U64(test, page_test_built.item.lang.len, 0u);
}

static void page_test_gather_heavy(const void *raw, const posting_order_key *item,
                                   posting_page_wait_row *row, posting_view_buf *text_buf) {
    (void)raw;
    *row = (posting_page_wait_row){.has_post_id = 1u, .has_pub_id = 1u, .channel = 1u, .group = 5u,
                                   .title = core_str_from_cstr("A very long event title for budget check 0123456789abcdef"),
                                   .channel_name = core_str_from_cstr("abcdefghijklmnopqrstuvwxyz012345"),
                                   .text = {page_test_long_text, sizeof page_test_long_text},
                                   .event_start_utc = 1800086400, .base_offset_s = 0,
                                   .lang = {'e', 'n'}};
    memcpy(row->item_id, item->item_id, EDITORIAL_ID_BYTES);
    memcpy(row->post_id, item->item_id, EDITORIAL_ID_BYTES);
    memcpy(row->pub_id, item->item_id, EDITORIAL_ID_BYTES);
    posting_view_buf_part_cstr(text_buf, POSTING_PART_REASON, " reason=", page_test_long_reason);
    posting_view_buf_part_cstr(text_buf, POSTING_PART_DO, " do=", page_test_long_step);
    posting_lines_put_row_end(text_buf);
}

static void page_test_fill_heavy_data(void) {
    memset(page_test_long_reason, 'r', 959u);
    memset(page_test_long_step, 's', 959u);
    for (size_t offset = 0u; offset < sizeof page_test_long_text; offset += 2u) {
        page_test_long_text[offset] = (char)0xD0;
        page_test_long_text[offset + 1u] = (char)0x94;
    }
    for (uint32_t index = 0u; index < 40u; index++) {
        page_test_id(page_test_chosen[index].item_id, 0x10u, index + 1u);
    }
}

static void page_test_budget_stops_cleanly(ctest_t *test) {
    page_test_budget_ctx ctx = {.count = 40u};
    posting_page_wait_source src = {.ctx = &ctx, .chosen = page_test_chosen, .room = &page_test_room,
                                    .gather = page_test_gather_heavy, .chosen_count = 40u, .total = 40u};
    rows_reply reply = {.fill_data = posting_page_fill_wait, .subject = &src, .table = &posting_columns_waiting_table};
    call_reply fixed = {0};
    rows_data data;
    rows_place place = {0};
    uint32_t seen = 0u;
    uint32_t bytes = 0u;
    uint64_t left = 0u;
    page_test_reset();
    page_test_fill_heavy_data();
    bytes = rows_prepare(&reply, 13835058055282163719u, &fixed);
    CHECK(test, bytes > 0u && bytes <= 65488u && fixed.overflow == 0u && fixed.is_error == 0u);
    rows_fill_asked(&reply, &fixed, page_test_tail);
    CHECK(test, rows_data_open(&data, page_test_tail, bytes, &posting_columns_waiting_table));
    while (rows_data_next(&data, &place)) {
        CHECK(test, page_test_cell(&data, place, "id").len == 32u);
        seen += 1u;
    }
    left = rows_data_rest(&data, (rows_place){0u, bytes}, POSTING_COLUMNS_SHAPE_WAITING);
    CHECK(test, seen < 40u && seen > 0u);
    CHECK_EQ_U64(test, seen + left, 40u);
}

static void page_test_moved_helpers(ctest_t *test) {
    char room[128];
    posting_view_buf buf = {.data = room, .cap = sizeof room - 1u};
    core_str_t words = core_str_from_cstr("hello\n");
    ev_bytes tail = {.bytes = (const unsigned char *)words.ptr, .len = 6u};
    approval_words_post post = {.content = &page_test_content, .will = {.kind = APPROVAL_WORDS_GOES_OUT,
                                                                        .takes_back = PUB_FOLLOW_TAKEN_SOON}};
    posting_page_put_answer_words(&buf, tail);
    CHECK_EQ_U64(test, buf.used, 7u);
    buf.used = 0u;
    posting_page_put_taken_down(&buf, &post);
    CHECK(test, buf.used > 0u);
    CHECK(test, !posting_page_old_post_stays(&post));
}

static void page_test_leaves_uses_single_post_time(ctest_t *test) {
    static const char proposed[] = "2027-01-24 09:00 with the whole week, at the latest 2027-01-25 07:00";
    posting_when_plan plan = {
        .kind = POSTING_WHEN_PLAN_HELD,
        .has_whole_week = 1u,
        .leaves = {.utc = 1800860400, .year = 2027u, .month = 1u, .day = 25u, .hour = 7u, .minute = 0u},
        .whole_week = {.utc = 1800781200, .year = 2027u, .month = 1u, .day = 24u, .hour = 9u, .minute = 0u}};
    posting_page_wait_row input = {.content = &page_test_content, .has_post_id = 1u, .channel = 1u,
                                   .group = 2u, .plan = plan};
    posting_view_buf text_buf = {.data = page_test_row_text, .cap = sizeof page_test_row_text,
                                 .parts = &page_test_parts};
    page_test_reset();
    posting_view_buf_part_cstr(&text_buf, POSTING_PART_PROPOSED, "proposed=", proposed);
    posting_view_buf_part_end(&text_buf);
    posting_page_build_wait(&input, &text_buf, &page_test_room, &page_test_built);
    CHECK_EQ_I64(test, page_test_built.item.leaves, 1800860400);
    CHECK(test, core_str_eq(page_test_built.item.leaves_words, core_str_from_cstr(proposed)));
}

CTEST_SUITE("posting_page",
            {"night_boundary", page_test_night_boundary},
            {"moved_event_night", page_test_moved_event_night},
            {"picture_states", page_test_picture_states},
            {"lang_test_leaves_and_fallbacks", page_test_lang_test_leaves_and_fallbacks},
            {"leaves_uses_single_post_time", page_test_leaves_uses_single_post_time},
            {"budget_stops_cleanly", page_test_budget_stops_cleanly},
            {"moved_helpers", page_test_moved_helpers})
