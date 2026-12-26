#include <string.h>

#include "systems/posting/editorial/failed_words/failed_words.h"
#include "systems/posting/editorial/post_names/post_names.h"
#include "systems/posting/editorial/posting_sheets/src/posting_sheets_internal.h"
#include "systems/posting/editorial/posting_values/posting_values.h"
#include "systems/posting/shared/posting_approval/posting_approval.h"

enum { SAID_LINE_LEAST = 8, SAID_MORE_BYTES = 3, SAID_SENTENCE_BYTES = 256, SAID_WAY_YES = FAILED_WORDS_SEND_AGAIN_ONLINE + 1, SAID_WAYS = SAID_WAY_YES + 1 };

typedef struct said_way {
    const char *lead;
    const char *end;
    const char *hint;
} said_way;

static const said_way SAID_WAY[SAID_WAYS] = {
    [FAILED_WORDS_SEND_AGAIN] = {"To send it after all, tell Claude: \"Send the post", " after all.\"",
                                 "Claude takes it back, shows you the text again and asks for your yes."},
    [FAILED_WORDS_SEND_AGAIN_ONLINE] = {"To send the new text after all, tell Claude: \"Send the new text of the post", " after all.\"",
                                        "The old post is still online. Claude tells you what is possible, shows you the text again and asks for your yes."},
    [SAID_WAY_YES] = {"Read the text. If it is right, tell Claude: \"Show me the post", ", I want to approve it.\"", ""}};

static int32_t clock_of(const posting_page_wait_row *row, const posting_sheets_viewer *viewer) {
    return viewer == NULL ? row->base_offset_s : viewer->base_offset_s;
}

posting_sheets_source posting_sheets_source_of(const posting_page_wait_row *row, const posting_sheets_viewer *viewer) {
    return (posting_sheets_source){.viewer = viewer,
                                   .content = row->content,
                                   .event_id = row->event_id,
                                   .text = row->text,
                                   .start_utc = row->event_start_utc,
                                   .base_offset_s = clock_of(row, viewer),
                                   .post_state = row->post_state,
                                   .channel = row->channel};
}

void posting_sheets_gather(const posting_page_wait_source *source, uint32_t index, posting_sheets_source *said, posting_columns_waiting *row) {
    posting_view_buf words = {.data = source->room->row_text, .cap = source->room->row_text_cap, .parts = source->room->parts};
    posting_page_wait_row input = {0};
    const posting_sheets_viewer *viewer = said->viewer;
    *source->room->parts = (posting_parts){0};
    source->gather(source->ctx, &source->chosen[index], &input, &words);
    input.base_offset_s = clock_of(&input, viewer);
    posting_page_build_wait(&input, &words, source->room, row);
    *said = posting_sheets_source_of(&input, viewer);
    posting_sheets_hide_row(&row->item, viewer);
}

static bool is_same_sign(char byte) {
    return ((unsigned char)byte & 0xC0u) == 0x80u;
}

static bool is_cut_name(core_str_t name) {
    size_t last = name.len;
    if (name.len == 0u || name.len > CALENDAR_TEXT_MAX) return false;
    last -= 1u;
    while (last > 0u && is_same_sign(name.ptr[last])) last -= 1u;
    return (size_t)CALENDAR_TEXT_MAX - name.len < name.len - last;
}

static core_str_t whole_words(core_str_t name, char room[POSTING_SHEETS_TITLE_BYTES]) {
    posting_view_buf buf = {.data = room, .cap = POSTING_SHEETS_TITLE_BYTES};
    size_t end = name.len;
    if (!is_cut_name(name)) return name;
    while (end > 0u && name.ptr[end - 1u] != ' ') end -= 1u;
    while (end > 0u && name.ptr[end - 1u] == ' ') end -= 1u;
    posting_view_buf_plain(&buf, name.ptr, end > 0u ? end : name.len);
    posting_view_buf_cstr(&buf, "\u2026");
    return (core_str_t){room, buf.used};
}

static core_str_t first_line(core_str_t text) {
    const core_str_t whole = core_str_trim(text);
    const char *end = whole.len == 0u ? NULL : memchr(whole.ptr, '\n', whole.len);
    const size_t bytes = end == NULL ? whole.len : (size_t)(end - whole.ptr);
    return bytes < SAID_LINE_LEAST ? whole : (core_str_t){whole.ptr, bytes};
}

static core_str_t first_words(core_str_t text, char room[POSTING_SHEETS_TITLE_BYTES]) {
    size_t used = 0u;
    size_t whole = 0u;
    for (size_t pos = 0u; pos < text.len; pos++) {
        const bool is_gap = (unsigned char)text.ptr[pos] <= (unsigned char)' ';
        if (is_gap && (used == 0u || room[used - 1u] == ' ')) continue;
        if (is_gap) whole = used;
        if (used == POSTING_SHEETS_TITLE_BYTES - SAID_MORE_BYTES) {
            if (whole == 0u) return posting_columns_beginning(text, room, POSTING_SHEETS_TITLE_BYTES);
            memcpy(room + whole, "\u2026", SAID_MORE_BYTES);
            return (core_str_t){room, whole + SAID_MORE_BYTES};
        }
        room[used] = ' ';
        if (!is_gap) room[used] = text.ptr[pos];
        used += 1u;
    }
    return core_str_trim((core_str_t){room, used});
}

bool posting_sheets_has_a_name(const posting_sheets_source *source) {
    const posting_content_event *event;
    if (source->content == NULL || source->event_id == NULL) return true;
    if (posting_approval_has_no_event(source->event_id)) return false;
    event = posting_lines_event(source->content, source->event_id);
    return event != NULL && event->has_name != 0u && event->name_len > 0u;
}

core_str_t posting_sheets_title(const posting_sheets_source *source, core_str_t name, char room[POSTING_SHEETS_TITLE_BYTES]) {
    core_str_t words;
    if (posting_sheets_has_a_name(source)) return whole_words(name, room);
    words = first_words(first_line(source->text), room);
    if (words.len > 0u) return words;
    return posting_approval_has_no_event(source->event_id) ? core_str_from_cstr("Post without an event") : name;
}

core_str_t posting_sheets_title_of(const posting_sheets_books *books, core_str_t number, char room[POSTING_SHEETS_TITLE_BYTES]) {
    uint8_t post_id[EDITORIAL_ID_BYTES];
    const posts_entry *entry = posting_values_parse_hex_id(number, post_id) ? posts_find(books->posts, post_id) : NULL;
    posting_sheets_source source = {.content = books->content};
    if (entry == NULL) return (core_str_t){0};
    source.event_id = entry->event_id;
    source.text = posts_text_of(books->posts, post_id);
    return posting_sheets_title(&source, post_names_title(books->content, entry), room);
}

static core_str_t about_of(const posting_sheets_source *source, const posting_columns_waiting *row) {
    const core_str_t none = {0};
    if (posting_sheets_has_a_name(source)) return core_str_eq(row->beginning, row->item.title) ? none : row->beginning;
    if (core_str_trim(source->text).len == 0u) return none;
    return posting_approval_has_no_event(source->event_id) ? core_str_from_cstr("Without an event") : row->item.title;
}

static bool is_for_a_yes(const posting_columns_item *item) {
    return item->can_approve != 0u && (item->state == POSTING_COLUMNS_STATE_NEEDS_YES || item->state == POSTING_COLUMNS_STATE_NEEDS_NEW_YES);
}

static size_t way_of(const posting_columns_item *item, const posting_sheets_source *source) {
    if (is_for_a_yes(item)) return SAID_WAY_YES;
    if (item->state != POSTING_COLUMNS_STATE_NOT_SENT || item->has_post_id == 0u || source->content == NULL) return FAILED_WORDS_OTHER_WAY;
    return (size_t)failed_words_way_of(source->content, item->post_id, source->post_state, item->step);
}

static uint8_t lacks_of(size_t way, const posting_columns_item *item, const posting_sheets_source *source) {
    if (way == SAID_WAY_YES) return posting_sheets_lacks_to_approve(source->viewer);
    if (way == FAILED_WORDS_OTHER_WAY) return posting_sheets_lacks_for_step(source->viewer, item->step);
    return posting_sheets_lacks_to_send_again(source->viewer);
}

static void put_line(rows *builder, uint16_t shape, const char *name, core_str_t text) {
    if (text.ptr == NULL || text.len == 0u) return;
    rows_begin(builder, shape);
    rows_text(builder, POSTING_SHEETS_LINE_KEY_ID, core_str_from_cstr(name));
    rows_text_masked(builder, POSTING_SHEETS_LINE_KEY_TEXT, text, ROWS_MASK_SPACE);
}

static void put_missing_right(posting_view_buf *buf, size_t way, uint8_t lacks, const posting_sheets_viewer *viewer) {
    static const char *const why[SAID_WAYS] = {"For the next step", "To send it after all", "To send the new text after all", ""};
    if (viewer != NULL && viewer->only_looks) posting_view_buf_cstr(buf, "This login only looks.");
    else if (way == SAID_WAY_YES) posting_sheets_put_no_yes(buf);
    else posting_sheets_put_lacking(buf, why[way], lacks);
}

static void put_way(rows *builder, uint8_t key, const posting_columns_item *item, const posting_sheets_source *source) {
    const size_t way = way_of(item, source);
    const uint8_t lacks = lacks_of(way, item, source);
    char room[SAID_SENTENCE_BYTES];
    posting_view_buf buf = {.data = room, .cap = sizeof room};
    if (lacks == 0u && SAID_WAY[way].lead == NULL) {
        posting_sheets_put_sentence(builder, key, posting_sheets_or_ask(posting_sheets_told(item->step, POSTING_COLUMNS_STATE_NONE), item));
        return;
    }
    if (lacks != 0u) {
        put_missing_right(&buf, way, lacks, source->viewer);
    } else {
        posting_view_buf_cstr(&buf, SAID_WAY[way].lead);
        posting_sheets_call(&buf, item, source);
        posting_view_buf_cstr(&buf, SAID_WAY[way].end);
    }
    rows_text(builder, key, (core_str_t){room, buf.used});
}

static void put_hint(rows *builder, const posting_columns_item *item, const posting_sheets_source *source) {
    const size_t way = way_of(item, source);
    const char *hint = SAID_WAY[way].hint;
    if (lacks_of(way, item, source) != 0u) return;
    if (hint == NULL) hint = item->step.len > 0u ? "These are words for Claude." : "";
    put_line(builder, POSTING_SHEETS_SHAPE_MORE, "hint", core_str_from_cstr(hint));
}

static void put_held(rows *builder, const posting_columns_item *item, const posting_sheets_source *source) {
    const goes_out_why why = posting_sheets_way_out(item, source);
    char room[POSTING_SHEETS_HELD_BYTES];
    if (why != GOES_OUT_BY_ITSELF) put_line(builder, POSTING_SHEETS_SHAPE_MORE, "held", posting_sheets_held_words(item, source, room));
}

static bool says_no_more(core_str_t needs, uint8_t state) {
    static const uint8_t same[] = {POSTING_COLUMNS_STATE_NEEDS_YES, POSTING_COLUMNS_STATE_PLANNED, POSTING_COLUMNS_STATE_SENDING,
                                   POSTING_COLUMNS_STATE_POSTED, POSTING_COLUMNS_STATE_NOT_SENT, POSTING_COLUMNS_STATE_TOO_LATE,
                                   POSTING_COLUMNS_STATE_TAKEN_BACK, POSTING_COLUMNS_STATE_BY_HAND, POSTING_COLUMNS_STATE_NO_TEXT,
                                   POSTING_COLUMNS_STATE_QUIET_DAY};
    const char *words = posting_columns_state_waiting(state);
    return memchr(same, state, sizeof same) != NULL && words != NULL && core_str_eq(needs, core_str_from_cstr(words));
}

static void put_reason(rows *builder, const posting_columns_item *item) {
    const core_str_t reason = posting_sheets_or_ask(posting_sheets_told(item->needs, item->state), item);
    if (reason.len == 0u || says_no_more(item->needs, item->state)) return;
    rows_begin(builder, POSTING_SHEETS_SHAPE_MORE);
    rows_text(builder, POSTING_SHEETS_LINE_KEY_ID, core_str_from_cstr("reason"));
    posting_sheets_put_sentence(builder, POSTING_SHEETS_LINE_KEY_TEXT, reason);
}

void posting_sheets_say_row(rows *builder, uint16_t shape, const posting_columns_waiting *row, const posting_sheets_source *source) {
    char room[POSTING_SHEETS_TITLE_BYTES];
    core_str_t title;
    if (row->item.has_item_id == 0u) return;
    title = posting_sheets_title(source, row->item.title, room);
    if (title.len > 0u) rows_text_masked(builder, POSTING_SHEETS_KEY_HEADING, title, ROWS_MASK_SPACE);
    if (shape == POSTING_SHEETS_SHAPE_NOT_SENT) put_way(builder, POSTING_SHEETS_KEY_WAY, &row->item, source);
    put_line(builder, POSTING_SHEETS_SHAPE_ABOUT, "about", about_of(source, row));
    if (shape == POSTING_SHEETS_SHAPE_NOT_SENT) put_hint(builder, &row->item, source);
    if (shape == POSTING_SHEETS_SHAPE_WAITING) put_reason(builder, &row->item);
    if (shape == POSTING_SHEETS_SHAPE_PLANNED) put_held(builder, &row->item, source);
}

static bool has_a_step(const posting_columns_item *item, const posting_sheets_source *source) {
    return way_of(item, source) != FAILED_WORDS_OTHER_WAY || posting_sheets_or_ask(item->step, item).len > 0u;
}

void posting_sheets_put_step(rows *builder, const posting_columns_item *item, const posting_sheets_source *source) {
    if (item->has_item_id == 0u || !has_a_step(item, source)) return;
    rows_begin(builder, POSTING_SHEETS_SHAPE_FACT);
    rows_text(builder, POSTING_SHEETS_FACT_KEY_ID, core_str_from_cstr("step"));
    rows_text(builder, POSTING_SHEETS_FACT_KEY_LABEL, core_str_from_cstr("Next step, through Claude"));
    put_way(builder, POSTING_SHEETS_FACT_KEY_WORDS, item, source);
    put_hint(builder, item, source);
}
