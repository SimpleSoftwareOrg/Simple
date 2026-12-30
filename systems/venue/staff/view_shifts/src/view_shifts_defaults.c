#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "lib/fmt/eutime/eutime.h"
#include "systems/venue/staff/view_shifts/src/view_shifts_glue.h"

enum { DAY_SECONDS = 86400 };

static bool view_shifts_series_block(const view_shifts_subject *subject, rows *builder, size_t index) {
    view_shifts_put_defaults(builder, subject, subject->scratch->series[index]);
    return true;
}

static void view_shifts_list_all(rows *builder, const view_shifts_subject *subject) {
    size_t total = shifts_default_series(subject->roster, subject->scratch->series, SHIFTS_SERIES_CAP);
    size_t count = total < SHIFTS_SERIES_CAP ? total : SHIFTS_SERIES_CAP;
    view_shifts_range range = {.offset = subject->answered->offset, .total = count};
    size_t shown;
    rows_begin(builder, VIEW_SHIFTS_SHAPE_HEAD);
    rows_unsigned(builder, VIEW_SHIFTS_KEY_COUNT, total);
    rows_literal(builder, " series with default shifts.\n");
    shown = view_shifts_items(subject, builder, &range, view_shifts_series_block);
    if (range.offset < count) view_shifts_put_more(builder, count - range.offset - shown, "series", range.offset + shown);
}

static void view_shifts_list_one(rows *builder, const view_shifts_subject *subject) {
    const uint8_t *series = subject->answered->series;
    const shifts_series *defaults = shifts_defaults_of(subject->roster, series);
    rows_begin(builder, VIEW_SHIFTS_SHAPE_HEAD);
    if (defaults == NULL) {
        rows_literal(builder, "0 series with default shifts: ");
        view_shifts_put_series(builder, subject, series);
        rows_literal(builder, " has none.\n");
        return;
    }
    rows_literal(builder, "1 series with default shifts.\n");
    view_shifts_put_defaults(builder, subject, defaults);
}

void view_shifts_fill_list_defaults(rows *builder, const void *subject) {
    const view_shifts_subject *view_subject = subject;
    if (view_subject->answered->target == STAFF_TARGET_NONE) {
        view_shifts_list_all(builder, view_subject);
    } else {
        view_shifts_list_one(builder, view_subject);
    }
}

static bool view_shifts_follows(const view_shifts_subject *subject, const venue_calendar_entry *entry, shifts_event *event) {
    shifts_reader reader = view_shifts_reader(subject);
    uint8_t series[STAFF_ID_BYTES];
    if (entry->core.brand == 0u || !venue_calendar_event_series(subject->calendar, entry->core.event_id, series)) return false;
    if (memcmp(series, subject->answered->series, STAFF_ID_BYTES) != 0) return false;
    return shifts_event_of(&reader, entry->core.event_id, event) && event->state == SHIFTS_STATE_PLANNED;
}

static bool view_shifts_starts_before(const calendar_event_set *left, const calendar_event_set *right) {
    if (left->start_utc != right->start_utc) return left->start_utc < right->start_utc;
    return memcmp(left->event_id, right->event_id, STAFF_ID_BYTES) < 0;
}

static bool view_shifts_ahead(const view_shifts_subject *subject, const calendar_event_set *core) {
    int64_t until = subject->now_utc + (int64_t)VIEW_SHIFTS_FOLLOW_DAYS * DAY_SECONDS;
    int64_t last_second = core->end_utc > core->start_utc ? core->end_utc - 1 : core->start_utc;
    if (eutime_night(last_second, VENUE_CALENDAR_UTC_OFFSET_S) < eutime_night(subject->now_utc, VENUE_CALENDAR_UTC_OFFSET_S)) return false;
    return eutime_night(core->start_utc, VENUE_CALENDAR_UTC_OFFSET_S) <= eutime_night(until - 1, VENUE_CALENDAR_UTC_OFFSET_S);
}

static const venue_calendar_entry *view_shifts_next_of_series(const view_shifts_subject *subject, const venue_calendar_entry *previous) {
    const venue_calendar_entry *next = NULL;
    for (size_t index = 0; index < VENUE_CALENDAR_EVENTS_CAP; index++) {
        const venue_calendar_entry *entry = venue_calendar_event_at(subject->calendar, index);
        if (entry == NULL || memcmp(entry->series, subject->answered->series, STAFF_ID_BYTES) != 0) continue;
        if (previous != NULL && !view_shifts_starts_before(&previous->core, &entry->core)) continue;
        if (next != NULL && !view_shifts_starts_before(&entry->core, &next->core)) continue;
        if (view_shifts_ahead(subject, &entry->core)) next = entry;
    }
    return next;
}

static size_t view_shifts_kept_of(const view_shifts_subject *subject, const shifts_event *event) {
    size_t count = view_shifts_view_of(subject, event);
    size_t kept = 0;
    for (size_t index = 0; index < count; index++) kept += subject->scratch->view[index].source == SHIFTS_KEPT ? 1u : 0u;
    return kept;
}

static void view_shifts_put_kept_line(rows *builder, const view_shifts_subject *subject, const shifts_event *event,
                                      const shifts_shift *shift) {
    rows_begin(builder, VIEW_SHIFTS_SHAPE_LINE);
    rows_literal(builder, "  ");
    words_put_date(builder, VIEW_SHIFTS_KEY_DAY, eutime_night(event->start_utc, VENUE_CALENDAR_UTC_OFFSET_S));
    rows_literal(builder, " | ");
    view_shifts_put_ename(builder, event);
    rows_literal(builder, " | event ");
    words_put_uuid(builder, VIEW_SHIFTS_KEY_ID, event->identity);
    rows_literal(builder, " | ");
    view_shifts_put_key(builder, subject, shift->position, shift->slot);
    rows_literal(builder, " | ");
    view_shifts_put_who(builder, subject, shift->person);
    rows_literal(builder, "\n");
}

static size_t view_shifts_put_kept_of(rows *builder, const view_shifts_subject *subject, const shifts_event *event, bool *cut) {
    size_t count = view_shifts_view_of(subject, event);
    size_t shown = 0;
    for (size_t index = 0; index < count && !*cut; index++) {
        rows mark = *builder;
        if (subject->scratch->view[index].source != SHIFTS_KEPT) continue;
        view_shifts_put_kept_line(builder, subject, event, &subject->scratch->view[index]);
        *cut = !view_shifts_fits(builder);
        if (*cut) rows_restore(builder, &mark);
        shown += *cut ? 0u : 1u;
    }
    return shown;
}

static size_t view_shifts_put_all_kept(rows *builder, const view_shifts_subject *subject) {
    const venue_calendar_entry *entry = view_shifts_next_of_series(subject, NULL);
    size_t shown = 0;
    bool cut = false;
    shifts_event event;
    rows_begin(builder, VIEW_SHIFTS_SHAPE_HEAD);
    rows_literal(builder, "Kept outside the set:\n");
    while (entry != NULL && !cut) {
        if (view_shifts_follows(subject, entry, &event)) shown += view_shifts_put_kept_of(builder, subject, &event, &cut);
        entry = view_shifts_next_of_series(subject, entry);
    }
    return shown;
}

static size_t view_shifts_count_followers(const view_shifts_subject *subject, size_t *kept) {
    const venue_calendar_entry *entry = view_shifts_next_of_series(subject, NULL);
    size_t followers = 0;
    shifts_event event;
    *kept = 0;
    while (entry != NULL) {
        if (view_shifts_follows(subject, entry, &event)) {
            followers++;
            *kept += view_shifts_kept_of(subject, &event);
        }
        entry = view_shifts_next_of_series(subject, entry);
    }
    return followers;
}

void view_shifts_put_followers(rows *builder, const view_shifts_subject *subject) {
    size_t kept = 0;
    size_t followers = view_shifts_count_followers(subject, &kept);
    size_t shown;
    rows_begin(builder, VIEW_SHIFTS_SHAPE_HEAD);
    rows_unsigned(builder, VIEW_SHIFTS_KEY_COUNT, followers);
    rows_literal(builder, followers == 1u ? " planned event of this series follows it.\n"
                                          : " planned events of this series follow it.\n");
    if (kept == 0u) return;
    shown = view_shifts_put_all_kept(builder, subject);
    if (shown == kept) return;
    rows_begin(builder, VIEW_SHIFTS_SHAPE_HEAD);
    rows_literal(builder, "More not shown: ");
    words_put_count(builder, VIEW_SHIFTS_KEY_COUNT, kept - shown, &(words_noun){"kept shift", "kept shifts"});
    rows_literal(builder, "; list_shifts with from_date and to_date shows them.\n");
}

static void view_shifts_put_set_head(rows *builder, const view_shifts_subject *subject, bool changed, bool cleared) {
    const uint8_t *series = subject->answered->series;
    if (cleared) {
        rows_literal(builder, changed ? "Cleared the default shifts of " : "Unchanged: ");
    } else {
        rows_literal(builder, changed ? "Set the default shifts of " : "Unchanged: the default shifts of ");
    }
    view_shifts_put_series(builder, subject, series);
    if (changed) {
        rows_literal(builder, ".\n");
    } else {
        rows_literal(builder, cleared ? " has no default shifts.\n" : " are already these.\n");
    }
}

void view_shifts_fill_set_defaults(rows *builder, const void *subject) {
    const view_shifts_subject *view_subject = subject;
    const shifts_series *defaults = shifts_defaults_of(view_subject->roster, view_subject->answered->series);
    rows_begin(builder, VIEW_SHIFTS_SHAPE_HEAD);
    view_shifts_put_set_head(builder, view_subject, view_subject->answered->outcome == STAFF_OUTCOME_CHANGED, defaults == NULL);
    if (defaults != NULL) view_shifts_put_defaults(builder, view_subject, defaults);
    view_shifts_put_followers(builder, view_subject);
    view_shifts_put_warning(builder, view_subject);
}
