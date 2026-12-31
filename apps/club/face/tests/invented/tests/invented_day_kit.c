#include "apps/club/face/tests/invented/tests/invented_day_kit.h"

#include <string.h>

#include "apps/club/face/tests/invented/invented_calendar.h"
#include "apps/club/face/tests/invented/invented_shifts.h"
#include "lib/base/core/buf.h"
#include "lib/sim/testfit/testfit.h"
#include "lib/fmt/jw/jw.h"
#include "lib/rt/evcontract/evcontract.h"
#include "lib/rt/evdecl/evdecl.h"
#include "systems/venue/calendar/catalog/calendar_catalog.h"

enum { INVENTED_DAY_HOSTILE_SCRATCH = 8192, INVENTED_DAY_FOLD_ROOM = 16384 };

typedef struct invented_day_text_span {
    const char *bytes;
    size_t length;
    size_t capacity;
} invented_day_text_span;

static char invented_day_kit_scratch[INVENTED_DAY_HOSTILE_SCRATCH];
static unsigned char invented_day_kit_fold_buf[INVENTED_DAY_FOLD_ROOM];

static core_str_t invented_day_kit_shown(void *context, uint8_t kind, core_str_t text) {
    (void)context;
    (void)kind;
    return text;
}

static bool invented_day_kit_rows_json(invented_day_club *club, const rows_data *data, json_writer_t *writer) {
    rows_words words = {.place = club->clean,
                        .capacity = sizeof club->clean,
                        .shown = invented_day_kit_shown,
                        .broken = core_str_from_cstr("?")};
    rows_place place = {0};
    bool written = true;
    json_w_begin_array(writer);
    while (written && rows_data_next(data, &place)) {
        written = rows_data_write(data, place, &words, writer);
    }
    json_w_end_array(writer);
    return written && json_w_ok(writer);
}

static const char *invented_day_kit_render(invented_day_club *club, const rows_table *table) {
    rows_data data;
    json_writer_t writer;
    core_buf_t out;
    rows_place missing;
    if (!rows_table_told(table) || !rows_data_open(&data, club->place, club->bytes, table)) {
        return NULL;
    }
    if (rows_data_unnamed(&data, &missing) || rows_data_idless(&data, &missing)) {
        return NULL;
    }
    if (!core_buf_init(&out, club->json, sizeof club->json) || !json_w_init(&writer, &out)) {
        return NULL;
    }
    if (!invented_day_kit_rows_json(club, &data, &writer)) {
        return NULL;
    }
    club->json[core_buf_str(&out).len] = '\0';
    return club->json;
}

bool invented_day_kit_load(invented_day_club *club, invented_words words) {
    return club != NULL && invented_calendar_fill(words, &club->calendar, &club->content) &&
           invented_shifts_people(&club->people) && invented_shifts_fill(words, &club->roster);
}

const char *invented_day_kit_night(invented_day_club *club, int32_t night) {
    calendar_view_night_read read = {.calendar = &club->calendar,
                                     .content = &club->content,
                                     .scratch = &club->calendar_scratch,
                                     .now_utc = INVENTED_NOW_S,
                                     .night = night};
    if (!calendar_view_night_collect(&read, club->place, sizeof club->place, &club->bytes)) {
        return NULL;
    }
    return invented_day_kit_render(club, &calendar_view_night_table);
}

const char *invented_day_kit_upcoming(invented_day_club *club, uint8_t rows) {
    calendar_view_upcoming_read read = {.calendar = &club->calendar,
                                        .scratch = &club->calendar_scratch,
                                        .now_utc = INVENTED_NOW_S,
                                        .rows = rows};
    if (!calendar_view_upcoming_collect(&read, club->place, sizeof club->place, &club->bytes)) {
        return NULL;
    }
    return invented_day_kit_render(club, &calendar_view_upcoming_table);
}

const char *invented_day_kit_mine(invented_day_club *club, uint32_t person, int32_t from_night, int32_t to_night) {
    view_shifts_mine_read read = {.roster = &club->roster,
                                  .calendar = &club->calendar,
                                  .people = &club->people,
                                  .scratch = &club->shifts_scratch,
                                  .now_utc = INVENTED_NOW_S,
                                  .person = person,
                                  .rows = 50u,
                                  .from_night = from_night,
                                  .to_night = to_night,
                                  .overlaps = &club->overlaps};
    if (!view_shifts_mine_collect(&read, club->place, sizeof club->place, &club->bytes)) {
        return NULL;
    }
    return invented_day_kit_render(club, &view_shifts_mine_table);
}

bool invented_day_kit_raw_has(const invented_day_club *club, const char *needle) {
    size_t length = strlen(needle);
    for (size_t index = 0; index + length <= club->bytes; index++) {
        if (memcmp(club->place + index, needle, length) == 0) {
            return true;
        }
    }
    return false;
}

bool invented_day_kit_row_counts(const invented_day_club *club, const rows_table *table, uint32_t *shown,
                                 uint64_t *rest) {
    rows_data data;
    rows_place place = {0};
    rows_place whole = {0};
    uint32_t count = 0u;
    if (club == NULL || table == NULL || shown == NULL || rest == NULL) {
        return false;
    }
    if (!rows_data_open(&data, club->place, club->bytes, table)) {
        return false;
    }
    while (rows_data_next(&data, &place)) {
        count++;
    }
    whole.end = data.bytes;
    *shown = count;
    *rest = rows_data_rest(&data, whole, table->shape);
    return true;
}

uint32_t invented_day_kit_count_text(const char *haystack, const char *needle) {
    uint32_t count = 0u;
    size_t step = strlen(needle);
    const char *found = haystack == NULL || step == 0u ? NULL : strstr(haystack, needle);
    while (found != NULL) {
        count++;
        found = strstr(found + step, needle);
    }
    return count;
}

bool invented_day_kit_whole_utf8(const char *bytes, size_t length) {
    size_t index = 0u;
    while (index < length) {
        unsigned char lead = (unsigned char)bytes[index];
        size_t width = lead >= 0xF0u ? 4u : lead >= 0xE0u ? 3u : lead >= 0xC0u ? 2u : 1u;
        if ((lead >= 0x80u && lead < 0xC0u) || index + width > length) {
            return false;
        }
        for (size_t step = 1u; step < width; step++) {
            if (((unsigned char)bytes[index + step] & 0xC0u) != 0x80u) {
                return false;
            }
        }
        index += width;
    }
    return index == length;
}

static size_t invented_day_kit_padded_len(const char *bytes, size_t capacity) {
    size_t length = 0u;
    while (length < capacity && bytes[length] != '\0') {
        length++;
    }
    return length;
}

static bool invented_day_kit_match_hostile(const invented_day_text_span *span, bool seen[INVENTED_HOSTILES]) {
    core_buf_t room;
    uint32_t max_bytes = span->capacity > 1u && span->capacity <= UINT32_MAX ? testfit_u32(span->capacity - 1u) : 0u;
    for (uint32_t number = 1u; number <= INVENTED_HOSTILES; number++) {
        if (!core_buf_init(&room, invented_day_kit_scratch, sizeof invented_day_kit_scratch)) {
            return false;
        }
        core_str_t expected = invented_hostile(number, max_bytes, &room);
        if (expected.len == span->length && memcmp(expected.ptr, span->bytes, span->length) == 0) {
            seen[number - 1u] = true;
            return true;
        }
    }
    return false;
}

static void invented_day_kit_visit_span(const invented_day_text_span *span, invented_day_counts *counts,
                                        bool *seen) {
    counts->total++;
    if (seen == NULL) {
        bool good = span->length <= span->capacity && span->capacity - span->length <= 3u &&
                    invented_day_kit_whole_utf8(span->bytes, span->length);
        counts->matched += good ? 1u : 0u;
        return;
    }
    counts->matched += invented_day_kit_match_hostile(span, seen) ? 1u : 0u;
}

static void invented_day_kit_visit_entry(const venue_calendar_content_entry *entry, invented_day_counts *counts,
                                         bool *seen) {
    invented_day_text_span fields[7] = {
        {entry->djs, entry->djs_bytes, sizeof entry->djs},
        {entry->description_en, entry->description_en_bytes, sizeof entry->description_en},
        {entry->description_bg, entry->description_bg_bytes, sizeof entry->description_bg},
        {entry->short_description_en, entry->short_description_en_bytes, sizeof entry->short_description_en},
        {entry->short_description_bg, entry->short_description_bg_bytes, sizeof entry->short_description_bg},
        {entry->dress_code, entry->dress_code_bytes, sizeof entry->dress_code},
        {entry->dress_code_bg, entry->dress_code_bg_bytes, sizeof entry->dress_code_bg}};
    for (size_t index = 0u; index < 7u; index++) {
        invented_day_kit_visit_span(&fields[index], counts, seen);
    }
    for (uint32_t ticket = 0u; ticket < entry->tickets_count; ticket++) {
        const calendar_ticket_row *row = &entry->tickets[ticket];
        invented_day_text_span english = {row->name_en, row->en_len, sizeof row->name_en};
        invented_day_text_span bulgarian = {row->name_bg, row->bg_len, sizeof row->name_bg};
        invented_day_kit_visit_span(&english, counts, seen);
        invented_day_kit_visit_span(&bulgarian, counts, seen);
    }
}

static void invented_day_kit_visit_all(const venue_calendar_calendar *calendar, const venue_calendar_content *content,
                                       invented_day_counts *counts, bool *seen) {
    invented_day_text_span series = {calendar->series[0].name,
                                     invented_day_kit_padded_len(calendar->series[0].name, sizeof calendar->series[0].name),
                                     sizeof calendar->series[0].name};
    invented_day_kit_visit_span(&series, counts, seen);
    for (uint32_t index = 0u; index < calendar->n_events; index++) {
        const venue_calendar_entry *event = &calendar->events[index];
        invented_day_text_span name = {event->name, invented_day_kit_padded_len(event->name, sizeof event->name),
                                       sizeof event->name};
        invented_day_text_span slug = {event->slug, invented_day_kit_padded_len(event->slug, sizeof event->slug),
                                       sizeof event->slug};
        invented_day_kit_visit_span(&name, counts, seen);
        invented_day_kit_visit_span(&slug, counts, seen);
    }
    for (uint32_t index = 0u; index < content->n_entries; index++) {
        invented_day_kit_visit_entry(&content->entries[index], counts, seen);
    }
}

void invented_day_kit_long_counts(const venue_calendar_calendar *calendar, const venue_calendar_content *content,
                                  invented_day_counts *counts) {
    memset(counts, 0, sizeof *counts);
    invented_day_kit_visit_all(calendar, content, counts, NULL);
}

void invented_day_kit_hostile_counts(const venue_calendar_calendar *calendar, const venue_calendar_content *content,
                                     invented_day_counts *counts) {
    bool seen[INVENTED_HOSTILES] = {false};
    memset(counts, 0, sizeof *counts);
    invented_day_kit_visit_all(calendar, content, counts, seen);
    for (uint32_t index = 0u; index < INVENTED_HOSTILES; index++) {
        counts->unique += seen[index] ? 1u : 0u;
    }
}

bool invented_day_kit_json_cell(const char *json, const char *key, const char *value) {
    if (json == NULL || key == NULL || value == NULL) {
        return false;
    }
    size_t key_len = strlen(key);
    size_t val_len = strlen(value);
    const char *found = strstr(json, key);
    if (found == NULL || found[key_len] != '"') {
        return false;
    }
    found += key_len + 1u;
    return strncmp(found, value, val_len) == 0 && found[val_len] == '"';
}

static void invented_day_kit_fold_content_kind(venue_calendar_content *target, uint16_t kind, const void *payload,
                                               uint32_t bytes) {
    const ev_selector *selector = &venue_calendar_content_module.selectors[0];
    ev_head head = {.len = bytes, .kind = kind, .seq = 1, .time_us = 0};
    for (uint16_t index = 0; index < selector->fold_count; index++) {
        const ev_fold *fold = &selector->folds[index];
        if (fold->kind == kind) {
            fold->fold(target, &head, payload);
            return;
        }
    }
}

static size_t invented_day_kit_append(size_t offset, const void *bytes, size_t count) {
    if (count > 0u) {
        memcpy(invented_day_kit_fold_buf + offset, bytes, count);
    }
    return offset + count;
}

static size_t invented_day_kit_pack_entry(const venue_calendar_content_entry *entry) {
    calendar_event_content_set fact = {.djs_bytes = entry->djs_bytes,
                                       .description_en_bytes = entry->description_en_bytes,
                                       .description_bg_bytes = entry->description_bg_bytes,
                                       .short_description_en_bytes = entry->short_description_en_bytes,
                                       .short_description_bg_bytes = entry->short_description_bg_bytes,
                                       .dress_code_bytes = entry->dress_code_bytes,
                                       .dress_code_bg_bytes = entry->dress_code_bg_bytes,
                                       .cut_fields = entry->cut_fields};
    memcpy(fact.event_id, entry->event_id, sizeof fact.event_id);
    return invented_day_kit_append(0u, &fact, sizeof fact);
}

static void invented_day_kit_replay_entry(venue_calendar_content *target, const venue_calendar_content_entry *entry) {
    size_t offset = invented_day_kit_pack_entry(entry);
    offset = invented_day_kit_append(offset, entry->djs, entry->djs_bytes);
    offset = invented_day_kit_append(offset, entry->description_en, entry->description_en_bytes);
    offset = invented_day_kit_append(offset, entry->description_bg, entry->description_bg_bytes);
    offset = invented_day_kit_append(offset, entry->short_description_en, entry->short_description_en_bytes);
    offset = invented_day_kit_append(offset, entry->short_description_bg, entry->short_description_bg_bytes);
    offset = invented_day_kit_append(offset, entry->dress_code, entry->dress_code_bytes);
    offset = invented_day_kit_append(offset, entry->dress_code_bg, entry->dress_code_bg_bytes);
    invented_day_kit_fold_content_kind(target, CALENDAR_EVENT_CONTENT_SET, invented_day_kit_fold_buf,
                                       testfit_u32(offset));
}

void invented_day_kit_replay_content(const venue_calendar_content *source, venue_calendar_content *target) {
    memset(target, 0, sizeof *target);
    for (uint32_t index = 0; index < source->n_entries; index++) {
        const venue_calendar_content_entry *entry = &source->entries[index];
        invented_day_kit_replay_entry(target, entry);
        if (entry->has_tickets != 0u) {
            calendar_event_tickets_set fact = {.count = entry->tickets_count, .cut = entry->tickets_cut};
            memcpy(fact.event_id, entry->event_id, sizeof fact.event_id);
            size_t offset = invented_day_kit_append(0u, &fact, sizeof fact);
            offset = invented_day_kit_append(offset, entry->tickets,
                                             (size_t)entry->tickets_count * sizeof entry->tickets[0]);
            invented_day_kit_fold_content_kind(target, CALENDAR_EVENT_TICKETS_SET, invented_day_kit_fold_buf,
                                               testfit_u32(offset));
        }
    }
}
