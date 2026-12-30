#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/base/core/units.h"
#include "systems/venue/calendar/calendar_view/src/calendar_view_glue.h"

enum { CENTS_PER_EURO = 100 };

static const char *const content_status_words[] = {"draft", "published", "completed", "cancelled", "hidden"};

enum { CONTENT_STATUS_WORDS = sizeof content_status_words / sizeof content_status_words[0] };

static const char *const content_cut_names[] = {
    "djs",
    "description_en",
    "description_bg",
    "short_description_en",
    "short_description_bg",
    "dress_code",
    "dress_code_bg",
    "tickets",
    "images",
};

enum { CONTENT_CUT_NAMES = sizeof content_cut_names / sizeof content_cut_names[0] };

static bool put_budget_check(rows *builder, const rows *mark) {
    if (rows_shown(builder) <= CALENDAR_VIEW_TEXT_BUDGET - CALENDAR_VIEW_CLOSING_RESERVE) return true;
    rows_restore(builder, mark);
    rows_begin(builder, CALENDAR_VIEW_SHAPE_LINE);
    rows_literal(builder, "truncated\n");
    return false;
}

static bool put_opt_text(rows *builder, const char *label, core_str_t slice) {
    rows_begin(builder, CALENDAR_VIEW_SHAPE_LINE);
    rows_literal(builder, label);
    rows_literal(builder, ": ");
    if (slice.len == 0u) {
        rows_literal(builder, "(none)\n");
        return true;
    }
    if (!calendar_view_valid_utf8(slice)) return false;
    rows_text_masked(builder, CALENDAR_VIEW_KEY_TEXT, slice, ROWS_MASK_SPACE);
    rows_literal(builder, "\n");
    return true;
}

static bool put_event_series_part(rows *builder, const calendar_view_subject *subject, const uint8_t series[16]) {
    static const uint8_t zero[16] = {0};
    core_str_t series_name = venue_calendar_series_name(subject->calendar, series);
    if (memcmp(series, zero, sizeof zero) == 0) {
        rows_literal(builder, "none");
        return true;
    }
    if (series_name.len == 0u) {
        words_put_uuid(builder, CALENDAR_VIEW_KEY_ID, series);
        return true;
    }
    if (!calendar_view_put_plain(builder, CALENDAR_VIEW_KEY_SERIES, series_name)) return false;
    rows_literal(builder, " (");
    words_put_uuid(builder, CALENDAR_VIEW_KEY_ID, series);
    rows_literal(builder, ")");
    return true;
}

static bool put_event_head(rows *builder, const calendar_view_subject *subject, const venue_calendar_entry *event) {
    core_str_t name = calendar_view_padded(event->name, sizeof event->name);
    rows_begin(builder, CALENDAR_VIEW_SHAPE_HEAD);
    if (!calendar_view_put_plain(builder, CALENDAR_VIEW_KEY_NAME, name)) return false;
    rows_literal(builder, "\nid: ");
    words_put_uuid(builder, CALENDAR_VIEW_KEY_ID, event->core.event_id);
    rows_literal(builder, "\ntime: ");
    words_put_date(builder, CALENDAR_VIEW_KEY_NIGHT, venue_calendar_event_night(event));
    rows_literal(builder, " ");
    calendar_view_put_span(builder, event->core.start_utc, event->core.end_utc);
    rows_literal(builder, " (local time)\nseries: ");
    if (!put_event_series_part(builder, subject, event->series)) return false;
    rows_literal(builder, "\nstatus: ");
    rows_literal(builder, event->core.status < CONTENT_STATUS_WORDS ? content_status_words[event->core.status] : "unknown");
    rows_literal(builder, "\n");
    return true;
}

static bool put_djs_line(rows *builder, const calendar_view_subject *subject, const uint8_t event_id[16]) {
    size_t count = venue_calendar_content_djs(subject->content, event_id, subject->scratch->djs,
                                              CALENDAR_DJS_COUNT_MAX);
    rows_begin(builder, CALENDAR_VIEW_SHAPE_LINE);
    rows_literal(builder, "djs: ");
    if (count == 0u) {
        rows_literal(builder, "(none)\n");
        return true;
    }
    for (size_t idx = 0; idx < count; idx++) {
        if (idx > 0u) rows_literal(builder, ", ");
        if (!calendar_view_valid_utf8(subject->scratch->djs[idx])) return false;
        rows_text_masked(builder, CALENDAR_VIEW_KEY_TEXT, subject->scratch->djs[idx], ROWS_MASK_SPACE);
    }
    rows_literal(builder, "\n");
    return true;
}

static bool put_text_field_checked(rows *builder, const calendar_view_subject *subject, const char *label,
                                   core_str_t slice) {
    rows mark = *builder;
    if (!put_opt_text(builder, label, slice)) {
        *subject->invalid = true;
        return false;
    }
    return put_budget_check(builder, &mark);
}

static bool put_text_body(rows *builder, const calendar_view_subject *subject,
                          const venue_calendar_content_entry *entry) {
    static const char *const labels[] = {"short_description_en", "short_description_bg", "description_en",
                                         "description_bg",       "dress_code",           "dress_code_bg"};
    enum { TEXT_FIELDS = sizeof labels / sizeof labels[0] };
    const char *const ptrs[TEXT_FIELDS] = {entry->short_description_en, entry->short_description_bg, entry->description_en,
                                 entry->description_bg,       entry->dress_code,           entry->dress_code_bg};
    const uint16_t lens[TEXT_FIELDS] = {entry->short_description_en_bytes, entry->short_description_bg_bytes,
                              entry->description_en_bytes,       entry->description_bg_bytes,
                              entry->dress_code_bytes,           entry->dress_code_bg_bytes};
    for (size_t idx = 0; idx < TEXT_FIELDS; idx++) {
        core_str_t slice = {ptrs[idx], lens[idx]};
        if (!put_text_field_checked(builder, subject, labels[idx], slice)) return false;
    }
    return true;
}

static bool put_text_section(rows *builder, const calendar_view_subject *subject,
                             const venue_calendar_content_entry *entry) {
    rows mark = *builder;
    if (entry == NULL || entry->has_content == 0u) {
        rows_begin(builder, CALENDAR_VIEW_SHAPE_LINE);
        rows_literal(builder, "content not mirrored\n");
        return true;
    }
    if (!put_djs_line(builder, subject, entry->event_id)) {
        *subject->invalid = true;
        return false;
    }
    if (!put_budget_check(builder, &mark)) return false;
    return put_text_body(builder, subject, entry);
}

static void put_price_cents(rows *builder, int64_t price) {
    uint64_t value = price < 0 ? 0u : (uint64_t)price;
    uint64_t euros = value / CENTS_PER_EURO;
    uint64_t cents = value % CENTS_PER_EURO;
    rows_unsigned(builder, CALENDAR_VIEW_KEY_COUNT, euros);
    rows_literal(builder, cents < CORE_DECIMAL_BASE ? ".0" : ".");
    rows_unsigned(builder, CALENDAR_VIEW_KEY_COUNT, cents);
    rows_literal(builder, " EUR");
}

static bool put_ticket_line(rows *builder, const calendar_ticket_row *row) {
    core_str_t name_en = {row->name_en, row->en_len <= CALENDAR_TICKET_NAME_EN_MAX ? row->en_len : 0u};
    core_str_t name_bg = {row->name_bg, row->bg_len <= CALENDAR_TICKET_NAME_BG_MAX ? row->bg_len : 0u};
    if (!calendar_view_valid_utf8(name_en) || !calendar_view_valid_utf8(name_bg)) return false;
    rows_begin(builder, CALENDAR_VIEW_SHAPE_LINE);
    rows_literal(builder, "- ");
    rows_text_masked(builder, CALENDAR_VIEW_KEY_TEXT, name_en, ROWS_MASK_SPACE);
    rows_literal(builder, " / ");
    rows_text_masked(builder, CALENDAR_VIEW_KEY_TEXT, name_bg, ROWS_MASK_SPACE);
    rows_literal(builder, " | ");
    put_price_cents(builder, row->price);
    rows_literal(builder, row->per_couple != 0u ? " | per couple\n" : " | per person\n");
    return true;
}

static bool put_list_head(rows *builder, const char *label, size_t count) {
    rows mark = *builder;
    rows_begin(builder, CALENDAR_VIEW_SHAPE_LINE);
    rows_literal(builder, label);
    if (count == 0u) {
        rows_literal(builder, "(none)\n");
        return false;
    }
    rows_unsigned(builder, CALENDAR_VIEW_KEY_COUNT, count);
    rows_literal(builder, "\n");
    return put_budget_check(builder, &mark);
}

static bool put_tickets_section(rows *builder, const calendar_view_subject *subject, const uint8_t event_id[16]) {
    size_t count = venue_calendar_content_tickets(subject->content, event_id, subject->scratch->tickets,
                                                  CALENDAR_TICKETS_MAX);
    if (!put_list_head(builder, "tickets: ", count)) return count == 0u;
    for (size_t idx = 0; idx < count; idx++) {
        rows mark = *builder;
        if (!put_ticket_line(builder, &subject->scratch->tickets[idx])) {
            *subject->invalid = true;
            return false;
        }
        if (!put_budget_check(builder, &mark)) return false;
    }
    return true;
}

static void put_image_line(rows *builder, const calendar_image_row *row) {
    core_str_t variant = {row->variant, row->var_len <= CALENDAR_IMAGE_VARIANT_MAX ? row->var_len : 0u};
    core_str_t url = {row->url, row->url_len <= CALENDAR_IMAGE_URL_MAX ? row->url_len : 0u};
    rows_begin(builder, CALENDAR_VIEW_SHAPE_LINE);
    rows_literal(builder, "- ");
    rows_text_masked(builder, CALENDAR_VIEW_KEY_TEXT, variant, ROWS_MASK_SPACE);
    rows_literal(builder, " | order ");
    rows_unsigned(builder, CALENDAR_VIEW_KEY_COUNT, row->order);
    rows_literal(builder, " | ");
    rows_text_masked(builder, CALENDAR_VIEW_KEY_TEXT, url, ROWS_MASK_SPACE);
    rows_literal(builder, "\n");
}

static bool put_images_section(rows *builder, const calendar_view_subject *subject, const uint8_t event_id[16]) {
    size_t count = venue_calendar_content_images(subject->content, event_id, subject->scratch->images,
                                                 CALENDAR_IMAGES_MAX);
    if (!put_list_head(builder, "images: ", count)) return count == 0u;
    for (size_t idx = 0; idx < count; idx++) {
        rows mark = *builder;
        put_image_line(builder, &subject->scratch->images[idx]);
        if (!put_budget_check(builder, &mark)) return false;
    }
    return true;
}

static void put_cut_line(rows *builder, uint16_t cut_mask) {
    bool first = true;
    if (cut_mask == 0u) return;
    rows_begin(builder, CALENDAR_VIEW_SHAPE_LINE);
    rows_literal(builder, "cut_fields: ");
    for (uint32_t bit = 0; bit < CONTENT_CUT_NAMES; bit++) {
        if (((uint32_t)cut_mask & (1u << bit)) == 0u) continue;
        if (!first) rows_literal(builder, ", ");
        rows_literal(builder, content_cut_names[bit]);
        first = false;
    }
    rows_literal(builder, "\n");
}

static void put_missing_event(rows *builder, const uint8_t event_id[16]) {
    rows_begin(builder, CALENDAR_VIEW_SHAPE_HEAD);
    rows_literal(builder, "event not found: ");
    words_put_uuid(builder, CALENDAR_VIEW_KEY_ID, event_id);
    rows_literal(builder, "\n");
}

void calendar_view_fill_content(rows *builder, const void *subject) {
    const calendar_view_subject *view_subject = subject;
    const uint8_t *event_id = view_subject->content_answered->event_id;
    const venue_calendar_entry *event = venue_calendar_event(view_subject->calendar, event_id);
    const venue_calendar_content_entry *content = venue_calendar_content_of(view_subject->content, event_id);
    if (event == NULL) {
        put_missing_event(builder, event_id);
        return;
    }
    if (!put_event_head(builder, view_subject, event)) {
        *view_subject->invalid = true;
        return;
    }
    if (!put_text_section(builder, view_subject, content)) return;
    if (!put_tickets_section(builder, view_subject, event_id)) return;
    if (!put_images_section(builder, view_subject, event_id)) return;
    put_cut_line(builder, venue_calendar_content_cut(view_subject->content, event_id));
}
