#include <stdbool.h>
#include <stdint.h>

#include "lib/fmt/eutime/eutime.h"
#include "systems/venue/staff/view_shifts/src/view_shifts_glue.h"

static bool view_shifts_event_block(const view_shifts_subject *subject, rows *builder, size_t index) {
    view_shifts_put_block(builder, subject, &subject->scratch->events[index]);
    return true;
}

typedef struct view_shifts_listing {
    const view_shifts_subject *subject;
    shifts_reader reader;
    venue_calendar_span span;
    size_t first;
    size_t total;
} view_shifts_listing;

static size_t view_shifts_held(const view_shifts_listing *listing) {
    size_t left = listing->total - listing->first;
    return left < VIEW_SHIFTS_EVENTS_CAP ? left : VIEW_SHIFTS_EVENTS_CAP;
}

static bool view_shifts_turn(view_shifts_listing *listing) {
    shifts_event last;
    shifts_range range = {.after = &last, .span = listing->span};
    if (listing->total - listing->first <= VIEW_SHIFTS_EVENTS_CAP) return false;
    last = listing->subject->scratch->events[VIEW_SHIFTS_EVENTS_CAP - 1];
    listing->first += VIEW_SHIFTS_EVENTS_CAP;
    return shifts_events_after(&listing->reader, &range, listing->subject->scratch->events, VIEW_SHIFTS_EVENTS_CAP) != 0u;
}

static void view_shifts_turn_back(view_shifts_listing *listing) {
    if (listing->first == 0u) return;
    listing->first = 0;
    listing->total = shifts_events_between(&listing->reader, &listing->span, listing->subject->scratch->events, VIEW_SHIFTS_EVENTS_CAP);
}

static void view_shifts_put_totals(rows *builder, view_shifts_listing *listing) {
    const view_shifts_scratch *scratch = listing->subject->scratch;
    uint64_t shifts = 0;
    uint64_t open = 0;
    do {
        for (size_t index = 0; index < view_shifts_held(listing); index++) {
            size_t count = view_shifts_view_of(listing->subject, &scratch->events[index]);
            shifts += count;
            for (size_t line = 0; line < count; line++) open += scratch->view[line].person == 0u ? 1u : 0u;
        }
    } while (view_shifts_turn(listing));
    rows_literal(builder, ", ");
    words_put_count(builder, VIEW_SHIFTS_KEY_COUNT, shifts, &(words_noun){"shift", "shifts"});
    rows_literal(builder, ", ");
    rows_unsigned(builder, VIEW_SHIFTS_KEY_COUNT, open);
    rows_literal(builder, " open.\n");
}

static size_t view_shifts_put_pages(rows *builder, view_shifts_listing *listing, size_t offset) {
    size_t reached = offset;
    size_t held;
    do {
        view_shifts_range range = {.offset = reached - listing->first, .total = view_shifts_held(listing)};
        held = listing->first + range.total;
        reached += view_shifts_items(listing->subject, builder, &range, view_shifts_event_block);
    } while (reached == held && view_shifts_turn(listing));
    return reached - offset;
}

static void view_shifts_put_listing(rows *builder, view_shifts_listing *listing) {
    size_t offset = listing->subject->answered->offset;
    view_shifts_put_totals(builder, listing);
    if (offset < listing->total) {
        size_t shown;
        view_shifts_turn_back(listing);
        while (offset - listing->first >= VIEW_SHIFTS_EVENTS_CAP && view_shifts_turn(listing)) continue;
        shown = view_shifts_put_pages(builder, listing, offset);
        view_shifts_put_more(builder, listing->total - offset - shown, "events", offset + shown);
    }
    view_shifts_put_warning(builder, listing->subject);
}

static void view_shifts_put_range_title(rows *builder, size_t total, const view_shifts_span *span) {
    rows_begin(builder, VIEW_SHIFTS_SHAPE_HEAD);
    words_put_count(builder, VIEW_SHIFTS_KEY_COUNT, total, &(words_noun){"event", "events"});
    rows_literal(builder, span->one_night ? " on " : " from ");
    words_put_date(builder, VIEW_SHIFTS_KEY_DAY, span->from_night);
    if (span->one_night) return;
    rows_literal(builder, " to ");
    words_put_date(builder, VIEW_SHIFTS_KEY_DAY, span->to_night);
}

static view_shifts_span view_shifts_default_week(const view_shifts_subject *subject, view_shifts_span span) {
    if (!span.upcoming) return span;
    span.from_night = eutime_night(subject->now_utc, VENUE_CALENDAR_UTC_OFFSET_S);
    span.to_night = span.from_night + VIEW_SHIFTS_DEFAULT_NIGHTS - 1;
    return span;
}

static void view_shifts_put_events(rows *builder, const view_shifts_subject *subject, view_shifts_span span) {
    view_shifts_listing listing = {.subject = subject, .reader = view_shifts_reader(subject)};
    view_shifts_span week = view_shifts_default_week(subject, span);
    listing.span = (venue_calendar_span){.from_utc = eutime_night_start_utc(week.from_night, VENUE_CALENDAR_UTC_OFFSET_S),
                                         .to_utc = eutime_night_start_utc(week.to_night + 1, VENUE_CALENDAR_UTC_OFFSET_S)};
    listing.total = shifts_events_between(&listing.reader, &listing.span, subject->scratch->events, VIEW_SHIFTS_EVENTS_CAP);
    view_shifts_put_range_title(builder, listing.total, &week);
    view_shifts_put_listing(builder, &listing);
}

static void view_shifts_put_one_event(rows *builder, const view_shifts_subject *subject) {
    view_shifts_listing listing = {.subject = subject, .total = 1};
    subject->scratch->events[0] = view_shifts_event_named(subject, subject->answered->event);
    rows_begin(builder, VIEW_SHIFTS_SHAPE_HEAD);
    rows_literal(builder, "1 event");
    view_shifts_put_listing(builder, &listing);
}

void view_shifts_fill_list(rows *builder, const void *subject) {
    const view_shifts_subject *view_subject = subject;
    const staff_answered_shifts *event = view_subject->answered;
    view_shifts_span span = {.offset = event->offset, .person = event->person, .from_night = event->from_night, .to_night = event->to_night,
                             .upcoming = event->target == STAFF_TARGET_NONE ? 1u : 0u,
                             .one_night = event->target == STAFF_TARGET_NIGHT ? 1u : 0u};
    if (event->person != 0u) {
        view_shifts_put_person_list(builder, view_subject, &span);
    } else if (event->target == STAFF_TARGET_EVENT) {
        view_shifts_put_one_event(builder, view_subject);
    } else {
        view_shifts_put_events(builder, view_subject, span);
    }
}

void view_shifts_fill_mine(rows *builder, const void *subject) {
    const view_shifts_subject *view_subject = subject;
    view_shifts_span span = {.offset = view_subject->answered->offset, .person = view_subject->answered->call.ticket.person,
                             .upcoming = 1, .mine = 1};
    view_shifts_put_person_list(builder, view_subject, &span);
}
