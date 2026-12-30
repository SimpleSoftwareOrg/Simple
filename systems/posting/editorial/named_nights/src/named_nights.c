#include "systems/posting/editorial/named_nights/named_nights.h"

#include <string.h>

#include "systems/posting/editorial/posting_fields/posting_fields.h"
#include "systems/posting/shared/post_week/post_week.h"
#include "systems/posting/shared/posting_approval/posting_approval.h"

static const char NAMED_FORM[] = "Refused: events must be a list of at most 8 event ids of the calendar, each 32 hex digits, none twice; an empty list"
                                 " names none.";
static const char NAMED_OWN[] = "Refused: this post is about one event and follows it already; events is only for a post without an event of its own.";
static const char NAMED_BLOB[] = "Refused: together with events give the text itself (text), not text_blob.";
static const char NAMED_FULL[] = "Refused: 32 other hand-written posts are watched already, so nobody could be told when an event that this text names"
                                 " changes. Nothing was stored. Write the post without `events` (in an edit: `events` as []), or wait until the week"
                                 " and the named events of one of them are over. Withdraw only a post that is not out yet: withdrawing one that is"
                                 " online takes its message down.";
static const char NAMED_LOST[] = "Refused: this post named nights, and their list was given up because 32 others needed the room. Nothing was stored."
                                 " Call edit again with the whole text in `text` and in `events` the ids of its nights, or [] for none.";

static const char NAMED_NO_ROOM[] = "has no room in posting now (it holds the 128 nearest). Leave it out of `events`.";

_Static_assert(POSTING_EVENT_BOOK_ROWS == 128, "the words give the places of the event book");
_Static_assert(sizeof NAMED_FULL <= NAMED_NIGHTS_WORDS_BYTES && sizeof NAMED_LOST <= NAMED_NIGHTS_WORDS_BYTES &&
                   sizeof NAMED_FORM <= NAMED_NIGHTS_WORDS_BYTES && sizeof NAMED_OWN <= NAMED_NIGHTS_WORDS_BYTES,
               "every refusal fits the room that the header promises");

static const uint8_t *named_id(const named_nights *given, uint32_t index) {
    return given->fact.event_ids + (size_t)index * EDITORIAL_ID_BYTES;
}

static bool named_twice(const named_nights *given, uint32_t index) {
    for (uint32_t other = 0; other < index; other++) {
        if (memcmp(named_id(given, other), named_id(given, index), EDITORIAL_ID_BYTES) == 0) return true;
    }
    return false;
}

bool named_nights_read(const json_value_t *events, named_nights *given) {
    memset(given, 0, sizeof *given);
    if (json_type(events) != JSON_ARRAY || json_len(events) > EDITORIAL_POST_NAMES_MOST) return false;
    for (uint32_t index = 0; index < json_len(events); index++) {
        core_str_t shown = {NULL, 0};
        if (!json_get_str(json_at(events, index), &shown)) return false;
        if (!posting_fields_parse_hex(shown, given->fact.event_ids + (size_t)index * EDITORIAL_ID_BYTES, EDITORIAL_ID_BYTES)) return false;
        if (named_twice(given, index)) return false;
        given->fact.count += 1u;
    }
    given->is_given = 1u;
    return true;
}

const char *named_nights_form(void) {
    return NAMED_FORM;
}

bool named_nights_unread(posting_view_buf *words, const json_value_t *events, bool is_inline, named_nights *given) {
    memset(given, 0, sizeof *given);
    if (events == NULL || (is_inline && named_nights_read(events, given))) return false;
    posting_view_buf_cstr(words, is_inline ? NAMED_FORM : NAMED_BLOB);
    return true;
}

static const char *named_why(const named_nights_ask *ask, const uint8_t *event_id) {
    const uint32_t slot = posting_event_book_find(ask->content->events, event_id);
    int64_t end_utc = 0;
    if (posting_event_times_removed(&ask->content->times, event_id)) return "was removed from the calendar. Leave it out of `events`.";
    if (posting_event_times_phase(&ask->content->times, event_id) == POSTING_EVENT_ENDED) return "is over. Leave it out of `events`.";
    if (!posting_event_times_end(&ask->content->times, event_id, &end_utc)) return "is not in the calendar.";
    if (slot >= POSTING_EVENT_BOOK_ROWS || ask->content->events[slot].has_core == 0) return NAMED_NO_ROOM;
    return post_week_look(&ask->content->events[slot]).is_public != 0 ? NULL : "is not published in the calendar. Publish it there first.";
}

static bool named_night_refused(posting_view_buf *words, const uint8_t *event_id, const char *why) {
    if (why == NULL) return false;
    posting_view_buf_cstr(words, "Refused: event ");
    posting_view_buf_hex(words, event_id, EDITORIAL_ID_BYTES);
    posting_view_buf_cstr(words, " ");
    posting_view_buf_cstr(words, why);
    return true;
}

static bool named_books_full(const named_nights_ask *ask) {
    if (!post_nights_has_room(&ask->content->names, ask->post_id, ask->now_utc)) return true;
    if (!post_nights_has_room(&ask->week->names, ask->post_id, ask->now_utc)) return true;
    return week_watch_find(ask->week, ask->post_id) == NULL && week_watch_full(ask->week, ask->now_utc);
}

static bool named_any(const named_nights_ask *ask, const named_nights *given) {
    if (given->is_given != 0) return given->fact.count > 0;
    return !post_nights_is_over(post_nights_find(&ask->content->names, ask->post_id), ask->now_utc);
}

static bool named_is_new(const named_nights_ask *ask, const named_nights *given) {
    uint8_t event_ids[POST_NIGHTS_MOST][POST_NIGHTS_ID_BYTES];
    const post_nights_list list = {.event_ids = event_ids, .end_utc = NULL, .post_id = ask->post_id, .count = given->fact.count};
    _Static_assert(sizeof event_ids == sizeof given->fact.event_ids, "a call names as many nights as a row holds");
    if (given->is_given == 0) return false;
    if (posting_content_names_lost(ask->content, ask->post_id) != POSTING_BOOK_NAMES_KEPT) return true;
    memcpy(event_ids, given->fact.event_ids, sizeof event_ids);
    return !post_nights_same(&ask->content->names, &list) || !post_nights_same(&ask->week->names, &list);
}

static bool named_one_refused(posting_view_buf *words, const named_nights_ask *ask, const named_nights *given) {
    for (uint32_t index = 0; given->is_given != 0 && index < given->fact.count; index++) {
        if (named_night_refused(words, named_id(given, index), named_why(ask, named_id(given, index)))) return true;
    }
    return false;
}

bool named_nights_refused(posting_view_buf *words, const named_nights_ask *ask, named_nights *given) {
    if (given->is_given != 0 && !posting_approval_has_no_event(ask->event_id)) {
        posting_view_buf_cstr(words, NAMED_OWN);
        return true;
    }
    if (given->is_given == 0 && posting_content_names_lost(ask->content, ask->post_id) == POSTING_BOOK_NAMES_UNKNOWN) {
        posting_view_buf_cstr(words, NAMED_LOST);
        return true;
    }
    if (named_one_refused(words, ask, given)) return true;
    if (named_any(ask, given) && named_books_full(ask)) {
        posting_view_buf_cstr(words, NAMED_FULL);
        return true;
    }
    memcpy(given->fact.post_id, ask->post_id, sizeof given->fact.post_id);
    given->is_new = named_is_new(ask, given) ? 1u : 0u;
    return false;
}
