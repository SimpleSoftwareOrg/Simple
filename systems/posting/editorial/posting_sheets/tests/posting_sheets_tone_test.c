#include <string.h>

#include "systems/posting/editorial/posting_sheets/src/posting_sheets_internal.h"
#include "systems/posting/editorial/posting_sheets/tests/posting_sheets_kit.h"
#include "systems/posting/editorial/posting_view/tests/posting_view_waiting_kit.h"
#include "systems/posting/shared/posting_approval/posting_approval.h"

static posting_sheets_kit_pair tone_pair;

static void fill_gathered(rows *builder, const void *subject) {
    posting_sheets_fill_waiting(builder, subject, &posting_sheets_kit_viewer);
}

static void fill_gathered_claude(rows *builder, const void *subject) {
    posting_page_fill_wait(builder, subject);
}

static posting_columns_waiting list_item_row(uint8_t state, const char *needs, const char *step) {
    posting_columns_waiting row = {.item = {.title = core_str_from_cstr("Quiz night"), .channel = core_str_from_cstr("Main"),
                                            .needs = core_str_from_cstr(needs), .step = core_str_from_cstr(step),
                                            .has_item_id = 1u, .has_post_id = 1u, .can_approve = 1u, .state = state}};
    row.item.item_id[0] = 1u;
    row.item.post_id[0] = 2u;
    return row;
}

typedef struct list_state_case {
    posting_columns_waiting row;
    uint16_t shape;
    uint8_t reserved[6];
} list_state_case;

static uint8_t list_no_event[EDITORIAL_ID_BYTES];
static posting_content_state list_content;

static void list_fill_case(rows *builder, const void *subject) {
    const list_state_case *spec = subject;
    const posting_sheets_source source = {.viewer = &posting_sheets_kit_viewer, .content = &list_content, .event_id = list_no_event,
                                          .text = core_str_from_cstr("Party words")};
    if (spec->shape == POSTING_SHEETS_SHAPE_WAITING) posting_sheets_put_waiting(builder, &spec->row);
    else if (spec->shape == POSTING_SHEETS_SHAPE_NOT_SENT) posting_sheets_put_not_sent(builder, &spec->row);
    else {
        const posting_columns_show post = {.item = spec->row.item, .text = source.text};
        posting_sheets_put_post(builder, &post);
        posting_sheets_put_where(builder, &spec->row.item, &source);
        posting_sheets_say_row(builder, POSTING_SHEETS_SHAPE_POST, &spec->row, &source);
        posting_sheets_put_facts(builder, &post, &source);
        posting_sheets_put_step(builder, &spec->row.item, &source);
        return;
    }
    posting_sheets_say_row(builder, spec->shape, &spec->row, &source);
}

static uint32_t list_tone_sum(const posting_sheets_kit_pair *pair, const rows_table *table) {
    return posting_sheets_kit_count(pair, table, POSTING_SHEETS_SHAPE_STATE_BAD) +
           posting_sheets_kit_count(pair, table, POSTING_SHEETS_SHAPE_STATE_ASKS) +
           posting_sheets_kit_count(pair, table, POSTING_SHEETS_SHAPE_STATE_CALM);
}

static void every_state_has_one_tone_and_none_has_two(ctest_t *test) {
    static const uint16_t want[26] = {
        POSTING_SHEETS_SHAPE_STATE_ASKS, POSTING_SHEETS_SHAPE_STATE_CALM, POSTING_SHEETS_SHAPE_STATE_CALM, POSTING_SHEETS_SHAPE_STATE_CALM,
        POSTING_SHEETS_SHAPE_STATE_CALM, POSTING_SHEETS_SHAPE_STATE_CALM, POSTING_SHEETS_SHAPE_STATE_BAD,  POSTING_SHEETS_SHAPE_STATE_BAD,
        POSTING_SHEETS_SHAPE_STATE_BAD,  POSTING_SHEETS_SHAPE_STATE_BAD,  POSTING_SHEETS_SHAPE_STATE_CALM, POSTING_SHEETS_SHAPE_STATE_ASKS,
        POSTING_SHEETS_SHAPE_STATE_ASKS, POSTING_SHEETS_SHAPE_STATE_ASKS, POSTING_SHEETS_SHAPE_STATE_CALM, POSTING_SHEETS_SHAPE_STATE_CALM,
        POSTING_SHEETS_SHAPE_STATE_CALM, POSTING_SHEETS_SHAPE_STATE_ASKS, POSTING_SHEETS_SHAPE_STATE_CALM, POSTING_SHEETS_SHAPE_STATE_CALM,
        POSTING_SHEETS_SHAPE_STATE_CALM, POSTING_SHEETS_SHAPE_STATE_CALM, POSTING_SHEETS_SHAPE_STATE_BAD,  POSTING_SHEETS_SHAPE_STATE_BAD,
        POSTING_SHEETS_SHAPE_STATE_ASKS, POSTING_SHEETS_SHAPE_STATE_ASKS};
    static list_state_case work;
    posting_approval_mark_no_event(list_no_event);
    for (uint8_t state = 1u; state <= 26u; state++) {
        work = (list_state_case){.row = list_item_row(state, "", ""), .shape = POSTING_SHEETS_SHAPE_WAITING};
        posting_sheets_kit_write(&tone_pair, &work, list_fill_case, list_fill_case);
        CHECK_EQ_U64(test, list_tone_sum(&tone_pair, &posting_sheets_waiting_table), 1u);
        CHECK_EQ_U64(test, posting_sheets_kit_count(&tone_pair, &posting_sheets_waiting_table, want[state - 1u]), 1u);
        work.shape = POSTING_SHEETS_SHAPE_POST;
        posting_sheets_kit_write(&tone_pair, &work, list_fill_case, list_fill_case);
        CHECK_EQ_U64(test, list_tone_sum(&tone_pair, &posting_sheets_post_table), 1u);
        CHECK_EQ_U64(test, posting_sheets_kit_count(&tone_pair, &posting_sheets_post_table, want[state - 1u]), 1u);
    }
    CHECK_EQ_U64(test, posting_sheets_state_shape(0u), 0u);
    CHECK_EQ_U64(test, posting_sheets_state_shape(27u), 0u);
}

static bool list_holds_bytes(const unsigned char *haystack, uint32_t length, core_str_t needle) {
    if (needle.len == 0u) return true;
    for (uint32_t pos = 0u; pos + needle.len <= length; pos++) {
        if (memcmp(haystack + pos, needle.ptr, needle.len) == 0) return true;
    }
    return false;
}

static bool list_line_on_post(const posting_sheets_kit_pair *post_pair, const rows_table *list_table, uint16_t shape, const char *column) {
    rows_table own = *list_table;
    rows_data data;
    rows_place place = {0};
    char digits[ROWS_DIGITS_BYTES];
    if (!rows_data_open(&data, tone_pair.sheet, tone_pair.sheet_bytes, list_table)) return false;
    own.shape = shape;
    data.table = &own;
    while (rows_data_next(&data, &place)) {
        const core_str_t text = rows_data_text(&data, place, core_str_from_cstr(column), digits);
        if (!list_holds_bytes(post_pair->sheet, post_pair->sheet_bytes, text)) return false;
    }
    return true;
}

static void a_doubt_and_moved_sentences_stand_on_list_and_page(ctest_t *test) {
    static posting_sheets_kit_pair post_pair;
    static list_state_case work;
    posting_approval_mark_no_event(list_no_event);
    for (uint8_t state = 1u; state <= 26u; state++) {
        work = (list_state_case){.row = list_item_row(state, "a picture", "withdraw it"), .shape = POSTING_SHEETS_SHAPE_POST};
        posting_sheets_kit_write(&post_pair, &work, list_fill_case, list_fill_case);
        work.shape = POSTING_SHEETS_SHAPE_WAITING;
        posting_sheets_kit_write(&tone_pair, &work, list_fill_case, list_fill_case);
        if (state == POSTING_COLUMNS_STATE_NOT_SURE || state == POSTING_COLUMNS_STATE_STILL_ONLINE) {
            CHECK_EQ_U64(test, posting_sheets_kit_count(&tone_pair, &posting_sheets_waiting_table, POSTING_SHEETS_SHAPE_WARNING), 1u);
            CHECK(test, list_line_on_post(&post_pair, &posting_sheets_waiting_table, POSTING_SHEETS_SHAPE_WARNING, "text"));
        }
        CHECK(test, list_line_on_post(&post_pair, &posting_sheets_waiting_table, POSTING_SHEETS_SHAPE_ABOUT, "text"));
        CHECK(test, list_line_on_post(&post_pair, &posting_sheets_waiting_table, POSTING_SHEETS_SHAPE_MORE, "text"));
        work.shape = POSTING_SHEETS_SHAPE_NOT_SENT;
        posting_sheets_kit_write(&tone_pair, &work, list_fill_case, list_fill_case);
        CHECK(test, list_line_on_post(&post_pair, &posting_sheets_not_sent_table, POSTING_SHEETS_SHAPE_MORE, "text"));
        CHECK(test, list_line_on_post(&post_pair, &posting_sheets_not_sent_table, POSTING_SHEETS_SHAPE_NOT_SENT, "way"));
        CHECK(test, posting_sheets_kit_holds(post_pair.sheet, post_pair.sheet_bytes, "Main"));
    }
}

static void tell_claude_stands_on_the_post_page(ctest_t *test) {
    const list_state_case post = {.row = list_item_row(POSTING_COLUMNS_STATE_NEEDS_YES, "", ""), .shape = POSTING_SHEETS_SHAPE_POST};
    posting_approval_mark_no_event(list_no_event);
    posting_sheets_kit_write(&tone_pair, &post, list_fill_case, list_fill_case);
    CHECK(test, posting_sheets_kit_holds(tone_pair.sheet, tone_pair.sheet_bytes, "tell Claude:"));
    CHECK(test, posting_sheets_kit_cell(&tone_pair, POSTING_SHEETS_SHAPE_POST, 0u, "way").len > 0u);
    CHECK(test, posting_sheets_kit_holds(tone_pair.sheet, tone_pair.sheet_bytes, "Without an event"));
}

static uint32_t tone_gathers;

static void gather_channels(const void *raw, const posting_order_key *item, posting_page_wait_row *row, posting_view_buf *words) {
    const bool two = raw != NULL;
    const char *chan = two && item->slot == 1u ? "Second" : "Main";
    (void)words;
    tone_gathers += 1u;
    *row = (posting_page_wait_row){.has_post_id = 1u, .channel = 1u, .title = core_str_from_cstr("Quiz night"),
                                   .channel_name = core_str_from_cstr(chan)};
    row->post_id[0] = (uint8_t)(item->slot + 1u);
}

static uint8_t tone_channel_of(const void *raw, const posting_order_key *item) {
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
    const posting_page_wait_source one = {.chosen = chosen, .room = &room, .gather = gather_channels, .channel_of = tone_channel_of,
                                          .chosen_count = 2u, .total = 2u};
    const posting_page_wait_source two = {.ctx = &one, .chosen = chosen, .room = &room, .gather = gather_channels, .channel_of = tone_channel_of,
                                          .chosen_count = 2u, .total = 2u};
    posting_sheets_kit_write(&tone_pair, &one, fill_gathered, fill_gathered_claude);
    CHECK_EQ_U64(test, posting_sheets_kit_count(&tone_pair, &posting_sheets_waiting_table, POSTING_SHEETS_SHAPE_CHANNEL), 0u);
    posting_sheets_kit_write(&tone_pair, &two, fill_gathered, fill_gathered_claude);
    CHECK_EQ_U64(test, posting_sheets_kit_count(&tone_pair, &posting_sheets_waiting_table, POSTING_SHEETS_SHAPE_CHANNEL), 2u);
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
                                             .channel_of = tone_channel_of, .chosen_count = 2u, .total = 2u};
    tone_gathers = 0u;
    posting_sheets_kit_write(&tone_pair, &source, fill_gathered, fill_nothing);
    CHECK_EQ_U64(test, posting_sheets_kit_count(&tone_pair, &posting_sheets_waiting_table, POSTING_SHEETS_SHAPE_WAITING), 2u);
    CHECK_EQ_U64(test, tone_gathers, 2u);
}

static void short_title_stops_at_sixty_letters(ctest_t *test) {
    static const char sixty[] = "aaaaaaaaaaaaaaaaaaaaaaaaaaaa bbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb";
    static const char over[] = "aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa bbbbbbbbbbbbbbbbbbbbb";
    static const char solid[] = "aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa";
    list_state_case longer = {.row = list_item_row(POSTING_COLUMNS_STATE_NEEDS_YES, "", ""), .shape = POSTING_SHEETS_SHAPE_WAITING};
    core_str_t got;
    memset(list_no_event, 0, sizeof list_no_event);
    list_content.events[0] = (posting_content_event){.used = 1u, .has_name = 1u, .name_len = 1u};
    longer.row.item.title = core_str_from_cstr(sixty);
    posting_sheets_kit_write(&tone_pair, &longer, list_fill_case, list_fill_case);
    got = posting_sheets_kit_cell(&tone_pair, POSTING_SHEETS_SHAPE_WAITING, 0u, "title_short");
    CHECK_EQ_MEM(test, got.ptr, got.len, sixty, 60u);
    longer.row.item.title = core_str_from_cstr(over);
    posting_sheets_kit_write(&tone_pair, &longer, list_fill_case, list_fill_case);
    got = posting_sheets_kit_cell(&tone_pair, POSTING_SHEETS_SHAPE_WAITING, 0u, "title_short");
    CHECK(test, got.len == 43u && memcmp(got.ptr, over, 40u) == 0 && memcmp(got.ptr + 40u, "\u2026", 3u) == 0);
    longer.row.item.title = core_str_from_cstr(solid);
    posting_sheets_kit_write(&tone_pair, &longer, list_fill_case, list_fill_case);
    got = posting_sheets_kit_cell(&tone_pair, POSTING_SHEETS_SHAPE_WAITING, 0u, "title_short");
    CHECK(test, got.len == 63u && memcmp(got.ptr, solid, 60u) == 0 && memcmp(got.ptr + 60u, "\u2026", 3u) == 0);
}

CTEST_SUITE("posting_sheets_tone",
            {"every_state_has_one_tone_and_none_has_two", every_state_has_one_tone_and_none_has_two},
            {"a_doubt_and_moved_sentences_stand_on_list_and_page", a_doubt_and_moved_sentences_stand_on_list_and_page},
            {"tell_claude_stands_on_the_post_page", tell_claude_stands_on_the_post_page},
            {"channels_show_only_when_more_than_one", channels_show_only_when_more_than_one},
            {"every_row_is_built_once", every_row_is_built_once},
            {"short_title_stops_at_sixty_letters", short_title_stops_at_sixty_letters})
