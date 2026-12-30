#include "systems/posting/editorial/posting_sheets/src/posting_sheets_internal.h"
#include "systems/posting/editorial/short_title/short_title.h"

void posting_sheets_put_words(rows *builder, uint8_t key, core_str_t text) {
    if (text.ptr != NULL && text.len > 0u) rows_text_masked(builder, key, text, ROWS_MASK_SPACE);
}

void posting_sheets_put_number(rows *builder, uint8_t key, const uint8_t item_id[POSTING_COLUMNS_ID_BYTES]) {
    char digits[POSTING_COLUMNS_ID_HEX_BYTES];
    posting_view_buf buf = {.data = digits, .cap = sizeof digits};
    posting_view_buf_hex(&buf, item_id, POSTING_COLUMNS_ID_BYTES);
    if (buf.used == sizeof digits) rows_text(builder, key, (core_str_t){digits, sizeof digits});
}

void posting_sheets_put_what(rows *builder, uint16_t shape, core_str_t number, const char *what) {
    rows_begin(builder, shape);
    rows_text(builder, POSTING_WHAT_KEY_ID, number);
    rows_text(builder, POSTING_WHAT_KEY_WHAT, core_str_from_cstr(what));
}

static void put_link(rows *builder, const posting_columns_item *item) {
    char link[sizeof "post:" - 1u + POSTING_COLUMNS_ID_HEX_BYTES];
    posting_view_buf buf = {.data = link, .cap = sizeof link};
    if (item->has_post_id == 0u) return;
    posting_view_buf_cstr(&buf, "post:");
    posting_view_buf_hex(&buf, item->post_id, POSTING_COLUMNS_ID_BYTES);
    if (buf.used == sizeof link) rows_text(builder, POSTING_ROW_KEY_TO_POST, (core_str_t){link, sizeof link});
}

static void put_names(rows *builder, const posting_columns_item *item, const posting_sheets_source *source) {
    char room[POSTING_SHEETS_TITLE_BYTES];
    char short_room[SHORT_TITLE_BYTES];
    const core_str_t name = posting_sheets_name(source, item->title, room);
    const char *event = posting_sheets_event_word(source);
    posting_sheets_put_words(builder, POSTING_ROW_KEY_NAME, name);
    if (name.len > 0u) posting_sheets_put_words(builder, POSTING_ROW_KEY_NAME_SHORT, short_title(name, short_room));
    if (event != NULL) rows_text(builder, POSTING_ROW_KEY_EVENT, core_str_from_cstr(event));
}

static bool is_usual(core_str_t needs, uint8_t state) {
    const char *words = posting_columns_state_waiting(state);
    return words != NULL && core_str_eq(needs, core_str_from_cstr(words));
}

static void put_reason(rows *builder, const posting_columns_item *item) {
    static const posting_sheets_said_keys keys = {POSTING_ROW_KEY_SAID, POSTING_ROW_KEY_UNSAID};
    if (is_usual(item->needs, item->state)) rows_text(builder, POSTING_ROW_KEY_UNSAID, core_str_from_cstr("usual"));
    else if (posting_sheets_is_to_ask(item->needs, item)) rows_text(builder, POSTING_ROW_KEY_UNSAID, core_str_from_cstr("ask"));
    else posting_sheets_put_said(builder, keys, item->needs, item->state);
}

static const char *look_of(const posting_columns_item *item, const posting_sheets_source *source) {
    static const char *const doubts[] = {[SHOWN_STATE_DOUBT_POST] = "post", [SHOWN_STATE_DOUBT_CHANGE] = "change",
                                         [SHOWN_STATE_DOUBT_DELETION] = "deletion", [SHOWN_STATE_DOUBT_OLDER] = "older"};
    const shown_state_facts facts = posting_sheets_facts_of(source);
    if (shown_state_old_is_online(item, source->content)) return "old_text";
    if (item->state == POSTING_COLUMNS_STATE_NOT_SURE) return doubts[shown_state_doubt_of(item, &facts)];
    return item->state == POSTING_COLUMNS_STATE_STILL_ONLINE || shown_state_unwanted_online(item, &facts) ? "left" : NULL;
}

static void put_look(rows *builder, const char *what) {
    posting_sheets_put_what(builder, POSTING_SHEETS_SHAPE_LOOK, core_str_from_cstr(what), what);
}

void posting_sheets_put_looks(rows *builder, const posting_columns_item *item, const posting_sheets_source *source) {
    const shown_state_facts facts = posting_sheets_facts_of(source);
    const char *first = look_of(item, source);
    const bool is_online_said = item->state == POSTING_COLUMNS_STATE_STILL_ONLINE || shown_state_old_is_online(item, source->content) ||
                                shown_state_unwanted_online(item, &facts);
    if (first != NULL) put_look(builder, first);
    if (item->state != POSTING_COLUMNS_STATE_NOT_SURE && (source->dropped_warnings & POSTING_PAGE_DROPPED_DOUBT) != 0u) put_look(builder, "post");
    if (!is_online_said && (source->dropped_warnings & POSTING_PAGE_DROPPED_ONLINE) != 0u) put_look(builder, "old_text");
}

static void put_night(rows *builder, const posting_columns_item *item, const posting_sheets_viewer *viewer) {
    if (item->has_night == 0u) return;
    rows_signed(builder, POSTING_ROW_KEY_NIGHT_DAY, item->night);
    rows_unsigned(builder, POSTING_ROW_KEY_OTHER_YEAR, posting_sheets_other_year(item->night, viewer));
}

void posting_sheets_put_row(rows *builder, const posting_sheets_line *line) {
    static const posting_sheets_moment_keys leaves = {POSTING_ROW_KEY_LEAVES_AT, POSTING_ROW_KEY_LEAVES_OTHER_YEAR};
    const posting_columns_item *item = &line->row->item;
    const char *state = posting_columns_state_word(item->state);
    if (item->has_item_id == 0u) return;
    rows_begin(builder, POSTING_SHEETS_SHAPE_POST);
    posting_sheets_put_number(builder, POSTING_ROW_KEY_ID, item->item_id);
    put_link(builder, item);
    put_names(builder, item, line->source);
    put_night(builder, item, line->source->viewer);
    posting_sheets_put_words(builder, POSTING_ROW_KEY_CHANNEL, item->channel);
    rows_unsigned(builder, POSTING_ROW_KEY_MANY_CHANNELS, line->many_channels ? 1u : 0u);
    if (state != NULL) rows_text(builder, POSTING_ROW_KEY_STATE, core_str_from_cstr(state));
    posting_sheets_put_moment(builder, leaves, item->leaves, line->source->viewer);
    rows_unsigned(builder, POSTING_ROW_KEY_TEST, item->test != 0u ? 1u : 0u);
    put_reason(builder, item);
    posting_sheets_put_way_out(builder, item, line->source);
    if (line->wants_looks) posting_sheets_put_looks(builder, item, line->source);
}
