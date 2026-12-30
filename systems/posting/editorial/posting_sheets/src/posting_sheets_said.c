#include <string.h>

#include "lib/fmt/jutf8/jutf8.h"
#include "systems/posting/editorial/post_names/post_names.h"
#include "systems/posting/editorial/posting_sheets/src/posting_sheets_internal.h"
#include "systems/posting/editorial/posting_values/posting_values.h"
#include "systems/posting/shared/posting_approval/posting_approval.h"

enum { NAME_LINE_LEAST = 8, NAME_MORE_BYTES = 3 };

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
                                   .channel = row->channel,
                                   .dropped_warnings = row->dropped_warnings};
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
    (void)posting_sheets_note_state(&row->item, said);
}

static bool is_same_sign(char byte) {
    return json_utf8_continues((unsigned char)byte);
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
    return bytes < NAME_LINE_LEAST ? whole : (core_str_t){whole.ptr, bytes};
}

static core_str_t first_words(core_str_t text, char room[POSTING_SHEETS_TITLE_BYTES]) {
    size_t used = 0u;
    size_t whole = 0u;
    for (size_t pos = 0u; pos < text.len; pos++) {
        const bool is_gap = (unsigned char)text.ptr[pos] <= (unsigned char)' ';
        if (is_gap && (used == 0u || room[used - 1u] == ' ')) continue;
        if (is_gap) whole = used;
        if (used == POSTING_SHEETS_TITLE_BYTES - NAME_MORE_BYTES) {
            if (whole == 0u) return posting_columns_beginning(text, room, POSTING_SHEETS_TITLE_BYTES);
            memcpy(room + whole, "\u2026", NAME_MORE_BYTES);
            return (core_str_t){room, whole + NAME_MORE_BYTES};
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

core_str_t posting_sheets_name(const posting_sheets_source *source, core_str_t name, char room[POSTING_SHEETS_TITLE_BYTES]) {
    if (posting_sheets_has_a_name(source)) return whole_words(name, room);
    return first_words(first_line(source->text), room);
}

const char *posting_sheets_event_word(const posting_sheets_source *source) {
    if (source->content == NULL || source->event_id == NULL) return NULL;
    if (posting_approval_has_no_event(source->event_id)) return "none";
    if (posting_sheets_has_a_name(source)) return "named";
    return posting_lines_event(source->content, source->event_id) == NULL ? "gone" : "nameless";
}

core_str_t posting_sheets_title(const posting_sheets_source *source, core_str_t name, char room[POSTING_SHEETS_TITLE_BYTES]) {
    const core_str_t words = posting_sheets_name(source, name, room);
    if (words.len > 0u || posting_sheets_has_a_name(source)) return words;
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
