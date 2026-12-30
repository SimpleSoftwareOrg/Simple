#include "systems/posting/assist/desk_jobs/desk_jobs.h"
#include "systems/posting/assist/manual/manual.h"
#include "systems/posting/channels/chan_keys/chan_keys.h"
#include "systems/posting/channels/chan_watch/chan_watch.h"
#include "systems/posting/editorial/alert_book/alert_book.h"
#include "systems/posting/editorial/drafting_book/drafting_book.h"
#include "systems/posting/editorial/editorial_rules/rules.h"
#include "systems/posting/editorial/posts_book/posts_book.h"
#include "systems/posting/editorial/pub_follow_book/pub_follow_book.h"
#include "systems/posting/editorial/pub_marks/pub_marks.h"
#include "systems/posting/editorial/publications_book/publications_book.h"
#include "systems/posting/editorial/schedule/schedule.h"
#include "systems/posting/editorial/week_batch/week_batch.h"
#include "systems/posting/shared/posting_content/posting_content.h"
#include "tools/fill/fill_tables.h"

static uint32_t coming_events(const void *state) {
    const drafting_state *book = state;
    uint32_t coming = 0;
    for (uint32_t place = 0; place < DRAFTING_EVENTS_CAP; place++) {
        const drafting_event *event = &book->events[place];
        coming += event->has_core != 0 && event->core.end_utc >= book->last_now_utc ? 1u : 0u;
    }
    return coming;
}

static const fill_table tables[] = {
    {"posting", "posting.content", "channels", sizeof(posting_content_state), offsetof(posting_content_state, channels),
     sizeof(((const posting_content_state *)0)->channels[0]), sizeof(((const posting_content_state *)0)->channels), FILL_PLACES, NULL},
    {"posting", "posting.content", "posts_dropped", sizeof(posting_content_state), offsetof(posting_content_state, posts_dropped),
     sizeof(((const posting_content_state *)0)->posts_dropped), 0, FILL_LOST, NULL},
    {"posting", "posting.content", "pubs_dropped", sizeof(posting_content_state), offsetof(posting_content_state, pubs_dropped),
     sizeof(((const posting_content_state *)0)->pubs_dropped), 0, FILL_LOST, NULL},
    {"posting", "posting.content", "times.refused", sizeof(posting_content_state), offsetof(posting_content_state, times.refused),
     sizeof(((const posting_content_state *)0)->times.refused), 0, FILL_LOST, NULL},
    {.system = "posting", .state = "editorial.drafting", .table = "events.coming", .state_bytes = sizeof(drafting_state),
     .room = DRAFTING_EVENTS_CAP, .kind = FILL_COUNTED, .count = coming_events},
    {"posting", "editorial.drafting", "routes", sizeof(drafting_state), offsetof(drafting_state, routes),
     sizeof(((const drafting_state *)0)->routes[0]), sizeof(((const drafting_state *)0)->routes), FILL_PLACES, NULL},
    {"posting", "channels.keys", "rows", sizeof(chan_keys_state), offsetof(chan_keys_state, rows),
     sizeof(((const chan_keys_state *)0)->rows[0]), sizeof(((const chan_keys_state *)0)->rows), FILL_PLACES, NULL},
    {"posting", "posting.content", "roles", sizeof(posting_content_state), offsetof(posting_content_state, roles),
     sizeof(((const posting_content_state *)0)->roles[0]), sizeof(((const posting_content_state *)0)->roles), FILL_PLACES, NULL},
    {"posting", "editorial.posts", "entries", sizeof(posts_state), offsetof(posts_state, entries),
     sizeof(((const posts_state *)0)->entries[0]), sizeof(((const posts_state *)0)->entries), FILL_PLACES, NULL},
    {"posting", "editorial.publications", "records", sizeof(publications_book), offsetof(publications_book, records),
     sizeof(((const publications_book *)0)->records[0]), sizeof(((const publications_book *)0)->records), FILL_PLACES, NULL},
    {"posting", "editorial.schedule", "entries", sizeof(schedule_state), offsetof(schedule_state, entries),
     sizeof(((const schedule_state *)0)->entries[0]), sizeof(((const schedule_state *)0)->entries), FILL_PLACES, NULL},
    {"posting", "editorial.rules", "quiet_dates", sizeof(rules_state), offsetof(rules_state, quiet_dates),
     sizeof(((const rules_state *)0)->quiet_dates[0]), sizeof(((const rules_state *)0)->quiet_dates), FILL_PLACES, NULL},
    {"posting", "editorial.rules", "terms", sizeof(rules_state), offsetof(rules_state, terms),
     sizeof(((const rules_state *)0)->terms[0]), sizeof(((const rules_state *)0)->terms), FILL_PLACES, NULL},
    {"posting", "editorial.rules", "scheduled", sizeof(rules_state), offsetof(rules_state, scheduled),
     sizeof(((const rules_state *)0)->scheduled[0]), sizeof(((const rules_state *)0)->scheduled), FILL_PLACES, NULL},
    {"posting", "editorial.week_batch", "records", sizeof(week_batch_state), offsetof(week_batch_state, records),
     sizeof(((const week_batch_state *)0)->records[0]), sizeof(((const week_batch_state *)0)->records), FILL_PLACES, NULL},
    {"posting", "editorial.pub_marks", "records", sizeof(pub_marks_state), offsetof(pub_marks_state, records),
     sizeof(((const pub_marks_state *)0)->records[0]), sizeof(((const pub_marks_state *)0)->records), FILL_PLACES, NULL},
    {"posting", "editorial.pub_follow", "actions", sizeof(pub_follow_state), offsetof(pub_follow_state, actions),
     sizeof(((const pub_follow_state *)0)->actions[0]), sizeof(((const pub_follow_state *)0)->actions), FILL_PLACES, NULL},
    {"posting", "editorial.pub_follow", "marks", sizeof(pub_follow_state), offsetof(pub_follow_state, marks),
     sizeof(((const pub_follow_state *)0)->marks[0]), sizeof(((const pub_follow_state *)0)->marks), FILL_PLACES, NULL},
    {"posting", "editorial.posting_alerts", "dropped", sizeof(posting_alerts_state), offsetof(posting_alerts_state, dropped),
     sizeof(((const posting_alerts_state *)0)->dropped), 0, FILL_LOST, NULL},
    {"posting", "channels.watch", "dropped", sizeof(chan_watch_book), offsetof(chan_watch_book, dropped),
     sizeof(((const chan_watch_book *)0)->dropped), 0, FILL_LOST, NULL},
    {"posting", "assist.desk_jobs", "open_count", sizeof(desk_jobs_state), offsetof(desk_jobs_state, open_count),
     sizeof(((const desk_jobs_state *)0)->open_count), DESK_JOBS_OPEN_CAP, FILL_NUMBER, NULL},
    {"posting", "assist.manual", "open_count", sizeof(manual_state), offsetof(manual_state, open_count),
     sizeof(((const manual_state *)0)->open_count), MANUAL_OPEN_CAP, FILL_NUMBER, NULL},
};

const fill_list fill_posting = {.tables = tables, .count = sizeof tables / sizeof tables[0]};
