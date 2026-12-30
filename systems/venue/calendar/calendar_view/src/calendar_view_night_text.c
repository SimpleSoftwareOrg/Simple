#include <stdbool.h>
#include <stdint.h>

#include "lib/base/core/buf.h"
#include "systems/venue/calendar/calendar_view/src/calendar_view_glue.h"

enum {
    NIGHT_MORE_BYTES = 16,
    NIGHT_CUT_MARK_BYTES = 3,
    NIGHT_SEPARATOR_BYTES = sizeof ", " - 1,
    NIGHT_TICKET_ID_BYTES = 40,
    NIGHT_UTF8_TAIL_MASK = 0xC0,
    NIGHT_UTF8_TAIL = 0x80
};

typedef struct calendar_view_night_field {
    core_str_t english;
    core_str_t bulgarian;
    size_t limit;
    uint8_t key;
    uint8_t reserved[7];
} calendar_view_night_field;

static char calendar_view_night_flat(char byte) {
    if (byte == '\n' || byte == '\r' || byte == '\t') return ' ';
    return byte;
}

static size_t calendar_view_night_letter_end(core_str_t text, size_t end) {
    size_t place = end;
    while (place > 0 && ((unsigned char)text.ptr[place] & NIGHT_UTF8_TAIL_MASK) == NIGHT_UTF8_TAIL) place--;
    return place;
}

static size_t calendar_view_night_cut_at(core_str_t text, size_t limit) {
    size_t most = limit - NIGHT_CUT_MARK_BYTES;
    for (size_t place = most; place > 0; place--) {
        if (calendar_view_night_flat(text.ptr[place]) == ' ') return place;
    }
    return calendar_view_night_letter_end(text, most);
}

static void calendar_view_night_put_cut(core_buf_t *out, core_str_t text, size_t limit) {
    size_t end = text.len <= limit ? text.len : calendar_view_night_cut_at(text, limit);
    for (size_t place = 0; place < end; place++) core_buf_put_char(out, calendar_view_night_flat(text.ptr[place]));
    if (end < text.len) core_buf_put_str(out, core_str_from_cstr("..."));
}

static size_t calendar_view_night_joined_bytes(const core_str_t *names, size_t count) {
    size_t bytes = count > 1 ? (count - 1) * NIGHT_SEPARATOR_BYTES : 0;
    for (size_t index = 0; index < count; index++) bytes += names[index].len;
    return bytes;
}

static size_t calendar_view_night_put_names(core_buf_t *out, const core_str_t *names, size_t count, size_t most) {
    size_t shown = 0;
    while (shown < count && core_buf_str(out).len + (shown > 0 ? NIGHT_SEPARATOR_BYTES : 0) + names[shown].len <= most) {
        if (shown > 0) core_buf_put_str(out, core_str_from_cstr(", "));
        core_buf_put_str(out, names[shown]);
        shown++;
    }
    return shown;
}

static size_t calendar_view_night_put_line_up(core_buf_t *out, const core_str_t *names, size_t count) {
    bool whole = calendar_view_night_joined_bytes(names, count) <= CALENDAR_VIEW_LINE_UP_BYTES;
    size_t most = whole ? CALENDAR_VIEW_LINE_UP_BYTES : CALENDAR_VIEW_LINE_UP_BYTES - NIGHT_MORE_BYTES;
    size_t shown = calendar_view_night_put_names(out, names, count, most);
    if (shown > 0) return shown;
    calendar_view_night_put_cut(out, names[0], most);
    return 1;
}

static void calendar_view_night_line_up(rows *builder, const calendar_view_night_read *read,
                                        const venue_calendar_entry *event) {
    char place[CALENDAR_VIEW_LINE_UP_BYTES + 1];
    core_buf_t out;
    core_str_t *names = read->scratch->djs;
    size_t count = read->content == NULL ? 0
                                         : venue_calendar_content_djs(read->content, event->core.event_id, names,
                                                                      CALENDAR_DJS_COUNT_MAX);
    if (count == 0) return;
    CORE_BUF_START(&out, place);
    size_t shown = calendar_view_night_put_line_up(&out, names, count);
    rows_text_data(builder, CALENDAR_VIEW_KEY_LINE_UP, core_buf_str(&out));
    rows_unsigned_data(builder, CALENDAR_VIEW_KEY_LINE_UP_MORE, count - shown);
}

static void calendar_view_night_put_field(rows *builder, const calendar_view_night_field *field) {
    char place[CALENDAR_VIEW_BEGINNING_BYTES + 1];
    core_buf_t out;
    core_str_t text = field->english.len > 0 ? field->english : field->bulgarian;
    if (text.len == 0) return;
    CORE_BUF_START(&out, place);
    calendar_view_night_put_cut(&out, text, field->limit);
    rows_text_data(builder, field->key, core_buf_str(&out));
}

static const venue_calendar_content_entry *calendar_view_night_entry(const calendar_view_night_read *read,
                                                                     const venue_calendar_entry *event) {
    if (read->content == NULL) return NULL;
    const venue_calendar_content_entry *entry = venue_calendar_content_of(read->content, event->core.event_id);
    return entry != NULL && entry->has_content != 0u ? entry : NULL;
}

static core_str_t calendar_view_night_stored(const char *bytes, size_t length, size_t capacity) {
    return (core_str_t){bytes, length <= capacity ? length : 0};
}

static const char *calendar_view_night_whole(const calendar_view_night_read *read, const venue_calendar_entry *event,
                                             const venue_calendar_content_entry *entry) {
    if (read->content != NULL && venue_calendar_content_cut(read->content, event->core.event_id) != 0u) return "cut";
    return entry == NULL ? "missing" : "whole";
}

void calendar_view_night_texts(rows *builder, const calendar_view_night_read *read, const venue_calendar_entry *event) {
    const venue_calendar_content_entry *entry = calendar_view_night_entry(read, event);
    calendar_view_night_field beginning = {.limit = CALENDAR_VIEW_BEGINNING_BYTES,
                                           .key = CALENDAR_VIEW_KEY_BEGINNING};
    calendar_view_night_field dress = {.limit = CALENDAR_VIEW_DRESS_BYTES,
                                       .key = CALENDAR_VIEW_KEY_DRESS};
    if (entry != NULL) {
        beginning.english = calendar_view_night_stored(entry->short_description_en, entry->short_description_en_bytes,
                                                       sizeof entry->short_description_en);
        beginning.bulgarian = calendar_view_night_stored(entry->short_description_bg, entry->short_description_bg_bytes,
                                                         sizeof entry->short_description_bg);
        dress.english = calendar_view_night_stored(entry->dress_code, entry->dress_code_bytes, sizeof entry->dress_code);
        dress.bulgarian = calendar_view_night_stored(entry->dress_code_bg, entry->dress_code_bg_bytes,
                                                     sizeof entry->dress_code_bg);
    }
    calendar_view_night_line_up(builder, read, event);
    calendar_view_night_put_field(builder, &beginning);
    calendar_view_night_put_field(builder, &dress);
    rows_text_data(builder, CALENDAR_VIEW_KEY_TEXTS, core_str_from_cstr(calendar_view_night_whole(read, event, entry)));
}

static void calendar_view_night_ticket_facts(rows *builder, const calendar_ticket_row *ticket, size_t place) {
    core_str_t english = calendar_view_night_stored(ticket->name_en, ticket->en_len, sizeof ticket->name_en);
    core_str_t bulgarian = calendar_view_night_stored(ticket->name_bg, ticket->bg_len, sizeof ticket->name_bg);
    core_str_t name = english.len > 0 ? english : bulgarian;
    if (name.len > 0) rows_text_data(builder, CALENDAR_VIEW_KEY_NAME, name);
    rows_unsigned_data(builder, CALENDAR_VIEW_KEY_NUMBER, place);
    rows_cents_data(builder, CALENDAR_VIEW_KEY_PRICE, ticket->price < 0 ? 0 : ticket->price);
    rows_unsigned_data(builder, CALENDAR_VIEW_KEY_FOR_TWO, ticket->per_couple != 0u ? 1u : 0u);
}

static void calendar_view_night_ticket(rows *builder, const venue_calendar_entry *event,
                                       const calendar_ticket_row *ticket, size_t place) {
    char identity[NIGHT_TICKET_ID_BYTES];
    char uuid[WORDS_UUID_BYTES];
    core_buf_t out;
    CORE_BUF_START(&out, identity);
    core_buf_put_str(&out, (core_str_t){uuid, words_uuid_text(event->core.event_id, uuid, sizeof uuid)});
    core_buf_put_char(&out, '.');
    core_buf_put_u64(&out, place);
    rows_begin(builder, CALENDAR_VIEW_SHAPE_NIGHT_TICKET);
    rows_text_data(builder, CALENDAR_VIEW_KEY_ROW, core_buf_str(&out));
    calendar_view_night_ticket_facts(builder, ticket, place);
}

void calendar_view_night_tickets(rows *builder, const calendar_view_night_read *read, const venue_calendar_entry *event) {
    calendar_ticket_row *tickets = read->scratch->tickets;
    size_t count = read->content == NULL ? 0
                                         : venue_calendar_content_tickets(read->content, event->core.event_id, tickets,
                                                                          CALENDAR_TICKETS_MAX);
    for (size_t index = 0; index < count && index < CALENDAR_TICKETS_MAX; index++) {
        calendar_view_night_ticket(builder, event, &tickets[index], index + 1);
    }
}
