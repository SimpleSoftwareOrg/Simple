#include "systems/posting/shared/post_week/post_week.h"

#include <string.h>

#include "systems/posting/shared/posting_approval/posting_approval.h"

enum {
    POST_WEEK_PUBLISHED = 1,
    POST_WEEK_COMPLETED = 2,
    POST_WEEK_CANCELLED = 3,
    POST_WEEK_HAS_CORE = 1,
    POST_WEEK_LONGEST_EVENT_DAYS = 7
};

_Static_assert(POSTING_EVENT_CORE == 0, "the first bit of a row stands for the event itself");
_Static_assert(POSTING_EVENT_BOOK_ROWS == POSTING_BOOK_SEATS, "one bit for each seat of the event book");
_Static_assert((int)POST_NIGHTS_ID_BYTES == (int)POSTING_EVENT_TIMES_ID_BYTES, "the names hold calendar ids");

static int64_t post_week_day(const post_week_source *source, int64_t utc) {
    return posting_zone_floor_div(utc + posting_zone_offset_s(&source->zone, utc), POSTING_ZONE_SECONDS_PER_DAY);
}

static bool post_week_holds(const post_week_source *source, int64_t first_day, int64_t utc) {
    const int64_t day = post_week_day(source, utc);
    return day >= first_day && day < first_day + POST_WEEK_DAYS;
}

uint8_t post_week_use_of(const posting_book_post *post) {
    if (post->state == POSTING_BOOK_POST_WITHDRAWN) return POST_NIGHTS_STOPPED;
    if (post->is_live != 0) return POST_NIGHTS_ONLINE;
    if (post->state == POSTING_BOOK_POST_REJECTED) return POST_NIGHTS_STOPPED;
    return post->state == POSTING_BOOK_POST_DRAFT ? POST_NIGHTS_DRAFT : POST_NIGHTS_WAITS;
}

post_week_seen post_week_told(int64_t start_utc, int64_t end_utc, uint8_t status) {
    const bool is_public = status == POST_WEEK_PUBLISHED || status == POST_WEEK_COMPLETED || status == POST_WEEK_CANCELLED;
    return (post_week_seen){.start_utc = start_utc, .end_utc = end_utc, .is_public = is_public ? 1u : 0u,
                            .is_cancelled = status == POST_WEEK_CANCELLED ? 1u : 0u};
}

post_week_seen post_week_look(const posting_event_book_event *event) {
    post_week_seen seen = post_week_told(event->start_utc, event->end_utc, event->status);
    if (event->has_core == 0) seen.is_public = 0;
    seen.name_len = event->name_len;
    memcpy(seen.name, event->name, sizeof seen.name);
    return seen;
}

static const post_nights_row *post_week_names(const post_week_source *source, const uint8_t post_id[POST_NIGHTS_ID_BYTES]) {
    return source->names == NULL ? NULL : post_nights_find(source->names, post_id);
}

static bool post_week_is_agreed(const post_week_source *source, int64_t first_day, const posting_event_book_event *event, bool is_named) {
    if (event->end_utc < posting_event_times_now(source->times)) return false;
    return post_week_look(event).is_public != 0 && (is_named || post_week_holds(source, first_day, event->start_utc));
}

posting_book_seats post_week_agreed(const post_week_source *source, const posting_book_post *post) {
    const post_nights_row *names = post_week_names(source, post->post_id);
    posting_book_seats agreed = {{0}};
    int64_t first_day;
    if (!posting_approval_has_no_event(post->event_id)) return agreed;
    first_day = post_week_day(source, post->event_start_utc);
    for (uint32_t slot = 0; slot < POSTING_EVENT_BOOK_ROWS; slot++) {
        const posting_event_book_event *event = &source->events[slot];
        if (event->used == 0 || event->has_core == 0) continue;
        if (!post_week_is_agreed(source, first_day, event, post_nights_place(names, event->event_id) < POST_NIGHTS_NONE)) continue;
        posting_book_seats_put(&agreed, slot, true);
    }
    return agreed;
}

static bool post_week_may_touch(const post_week_source *source, int64_t first_day, const posting_event_row *row) {
    int64_t last;
    if (row->used == 0 || (row->held & POST_WEEK_HAS_CORE) == 0 || row->end_utc < posting_event_times_now(source->times)) return false;
    last = post_week_day(source, row->end_utc);
    return last >= first_day && last < first_day + POST_WEEK_DAYS + POST_WEEK_LONGEST_EVENT_DAYS;
}

static uint8_t post_week_name_why(const post_week_source *source, const uint8_t event_id[POST_NIGHTS_ID_BYTES]) {
    const uint32_t slot = posting_event_book_find(source->events, event_id);
    if (posting_event_times_removed(source->times, event_id)) return POSTING_APPROVAL_EVENT_GONE;
    if (slot >= POSTING_EVENT_BOOK_ROWS || source->events[slot].has_core == 0) return POSTING_APPROVAL_EVENT_NO_ROOM;
    return post_week_look(&source->events[slot]).is_public != 0 ? POSTING_APPROVAL_OK : POSTING_APPROVAL_EVENT_NOT_PUBLIC;
}

static bool post_week_names_have_seats(const post_week_source *source, const posting_book_post *post) {
    const post_nights_row *names = post_week_names(source, post->post_id);
    const int64_t now_utc = posting_event_times_now(source->times);
    for (uint32_t index = 0; names != NULL && index < names->count; index++) {
        if (names->end_utc[index] < now_utc) continue;
        if (post_week_name_why(source, names->event_ids[index]) == POSTING_APPROVAL_EVENT_NO_ROOM) return false;
    }
    return true;
}

bool post_week_is_followed(const post_week_source *source, const posting_book_post *post) {
    int64_t first_day;
    if (!posting_approval_has_no_event(post->event_id)) return true;
    if (source->times->refused != 0) return false;
    first_day = post_week_day(source, post->event_start_utc);
    for (uint32_t index = 0; index < POSTING_EVENT_TIMES_ROWS; index++) {
        const posting_event_row *row = &source->times->rows[index];
        uint32_t slot;
        if (!post_week_may_touch(source, first_day, row)) continue;
        slot = posting_event_book_find(source->events, row->event_id);
        if (slot >= POSTING_EVENT_BOOK_ROWS || source->events[slot].has_core == 0) return false;
    }
    return post_week_names_have_seats(source, post);
}

post_week_named post_week_named_why(const post_week_source *source, const uint8_t post_id[POST_NIGHTS_ID_BYTES]) {
    const post_nights_row *names = post_week_names(source, post_id);
    const int64_t now_utc = posting_event_times_now(source->times);
    for (uint32_t index = 0; names != NULL && index < names->count; index++) {
        uint8_t why = POSTING_APPROVAL_OK;
        if (names->end_utc[index] >= now_utc) why = post_week_name_why(source, names->event_ids[index]);
        if (why != POSTING_APPROVAL_OK) return (post_week_named){.event_id = names->event_ids[index], .why = why};
    }
    return (post_week_named){.event_id = NULL};
}

static bool post_week_is_over(const post_week_seen *seen, int64_t now_utc) {
    return seen->end_utc < now_utc;
}

static bool post_week_same(const post_week_seen *before, const post_week_seen *after) {
    if (before->start_utc != after->start_utc || before->end_utc != after->end_utc) return false;
    if (before->is_public != after->is_public || before->is_cancelled != after->is_cancelled) return false;
    return before->name_len == after->name_len && memcmp(before->name, after->name, before->name_len) == 0;
}

static void post_week_hold(const post_week_change *change, bool is_held, bool is_gone) {
    for (uint32_t index = 0; index < POSTING_BOOK_POSTS; index++) {
        posting_book_post *post = &change->posts[index];
        if (!posting_book_seats_have(&post->week_events, change->slot)) continue;
        if (is_held) post->setup.marks |= POSTING_ROUTE_WEEK_CHANGED;
        if (is_gone) posting_book_seats_put(&post->week_events, change->slot, false);
    }
}

void post_week_changed(const post_week_change *change, const posting_event_book_event *event) {
    const post_week_seen after = post_week_look(event);
    if (post_week_same(&change->before, &after)) return;
    if (post_week_is_over(&change->before, change->now_utc) && post_week_is_over(&after, change->now_utc)) return;
    post_week_hold(change, true, false);
}

void post_week_gone(const post_week_change *change) {
    post_week_hold(change, !post_week_is_over(&change->before, change->now_utc), true);
}

static void post_week_hold_waiting(posting_book_post *post) {
    if (post->has_approval != 0 && post->is_live == 0) post->setup.marks |= POSTING_ROUTE_WEEK_CHANGED;
}

static void post_week_hold_post(posting_book_post *posts, const uint8_t post_id[POST_NIGHTS_ID_BYTES]) {
    const uint32_t slot = posting_book_find_post(posts, post_id);
    if (slot < POSTING_BOOK_POSTS) post_week_hold_waiting(&posts[slot]);
}

static void post_week_ask_again(posting_book_post *posts) {
    for (uint32_t index = 0; index < POSTING_BOOK_POSTS; index++) {
        if (posts[index].used == 0 || posts[index].names_lost != POSTING_BOOK_NAMES_OVER) continue;
        posts[index].names_lost = POSTING_BOOK_NAMES_UNKNOWN;
        post_week_hold_waiting(&posts[index]);
    }
}

static const posting_event_book_event *post_week_seat(const post_week_night *night) {
    const uint32_t slot = posting_event_book_find(night->events, night->event_id);
    return slot < POSTING_EVENT_BOOK_ROWS && night->events[slot].has_core != 0 ? &night->events[slot] : NULL;
}

static bool post_week_turned_off(const post_week_night *night, const post_week_seen *after) {
    const posting_event_book_event *seat = post_week_seat(night);
    if (after == NULL) return true;
    if (after->is_public == 0) return seat == NULL || post_week_look(seat).is_public != 0;
    return after->is_cancelled != 0 && (seat == NULL || post_week_look(seat).is_cancelled == 0);
}

static bool post_week_end_moved(const post_week_night *night, const post_week_seen *after, int64_t old_end_utc) {
    if (after == NULL || old_end_utc == POST_NIGHTS_END_UNKNOWN || old_end_utc == after->end_utc) return false;
    return old_end_utc >= night->now_utc || !post_week_is_over(after, night->now_utc);
}

void post_week_note_night(const post_week_night *night, const post_week_seen *after) {
    const bool is_off = post_week_turned_off(night, after);
    for (uint32_t index = 0; index < POST_NIGHTS_ROWS; index++) {
        const post_nights_row *row = &night->names->rows[index];
        const uint32_t place = post_nights_place(row, night->event_id);
        if (place >= POST_NIGHTS_NONE) continue;
        if (is_off || post_week_end_moved(night, after, row->end_utc[place])) post_week_hold_post(night->posts, row->post_id);
    }
    if (night->was_over != 0 && (is_off || !post_week_is_over(after, night->now_utc))) post_week_ask_again(night->posts);
}

bool post_week_was_over(const posting_event_times *times, const uint8_t event_id[POST_NIGHTS_ID_BYTES]) {
    return posting_event_times_phase(times, event_id) == POSTING_EVENT_ENDED || posting_event_times_removed(times, event_id);
}
