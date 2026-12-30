#include "systems/posting/editorial/named_nights/named_nights.h"
#include "systems/posting/editorial/unnamed_days/unnamed_days.h"
#include "systems/posting/editorial/week_words/week_words.h"
#include "systems/posting/shared/post_week/post_week.h"
#include "systems/posting/shared/posting_approval/posting_approval.h"

enum { NAMED_SECOND_US = 1000000 };

static const char NAMED_CANCELLED_LEAD[] = "The post names ";
static const char NAMED_CANCELLED_MORE[] = " and more cancelled events";
static const char NAMED_CANCELLED_CHECK[] = ": check that the text says so.\n";

_Static_assert(sizeof NAMED_CANCELLED_LEAD + WEEK_WORDS_NIGHT_BYTES + sizeof NAMED_CANCELLED_MORE + sizeof NAMED_CANCELLED_CHECK +
                       UNNAMED_DAYS_BYTES + 1u <= NAMED_NIGHTS_WORDS_BYTES,
               "a cancelled night and the longest question about unnamed days fit the room that the header promises");

named_nights_ask named_nights_ask_of(const posting_content_state *content, const week_watch_state *week, const posts_entry *entry, int64_t now_us) {
    return (named_nights_ask){.content = content, .week = week, .post_id = entry->post_id, .event_id = entry->event_id,
                              .now_utc = now_us / NAMED_SECOND_US, .start_utc = entry->event_start_utc};
}

static bool named_is_cancelled(const named_nights_ask *ask, const uint8_t *event_id) {
    const uint32_t slot = posting_event_book_find(ask->content->events, event_id);
    return slot < POSTING_EVENT_BOOK_ROWS && post_week_look(&ask->content->events[slot]).is_cancelled != 0;
}

static void named_put_cancelled(posting_view_buf *words, const named_nights_ask *ask, const named_nights *given) {
    uint32_t count = 0;
    for (uint32_t index = 0; given->is_given != 0 && index < given->fact.count; index++) {
        const uint8_t *event_id = given->fact.event_ids + (size_t)index * EDITORIAL_ID_BYTES;
        if (!named_is_cancelled(ask, event_id)) continue;
        count += 1u;
        if (count > 1u) continue;
        posting_view_buf_cstr(words, NAMED_CANCELLED_LEAD);
        week_words_put_night(words, ask->week, ask->post_id, event_id);
    }
    if (count > 1u) posting_view_buf_cstr(words, NAMED_CANCELLED_MORE);
    if (count > 0u) posting_view_buf_cstr(words, NAMED_CANCELLED_CHECK);
}

void named_nights_put_days(posting_view_buf *words, const named_nights_ask *ask, const named_nights *given, core_str_t text) {
    const post_nights_row *row = post_nights_find(&ask->week->names, ask->post_id);
    unnamed_days_ask days = {.week = ask->week, .text = text, .start_utc = ask->start_utc, .now_utc = ask->now_utc, .lead = ""};
    if (!posting_approval_has_no_event(ask->event_id)) return;
    named_put_cancelled(words, ask, given);
    if (given->is_given != 0) {
        days.event_ids = given->fact.event_ids;
        days.count = given->fact.count;
    } else if (row != NULL) {
        days.event_ids = row->event_ids[0];
        days.count = row->count;
    }
    const size_t before = words->used;
    unnamed_days_put(words, &days);
    if (words->used > before) posting_view_buf_raw(words, "\n", 1u);
}
