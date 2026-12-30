#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/editorial/posting_view/src/posting_view_internal.h"
#include "systems/posting/shared/posting_phase/posting_phase.h"

enum { NAMES_NOW = 1800000000, NAMES_DAY = 86400 };

static posting_content_state names_unit_content;
static posts_entry names_unit_entry;

static uint8_t names_unit_phase(const posts_entry *entry, int64_t now_utc) {
    posting_view_facts facts = {.content = &names_unit_content, .now_utc = now_utc};
    const post_known_books books = posting_facts_books(&facts);
    return post_known_phase(&books, entry, facts.now_utc);
}

static const posts_entry *names_unit_post(int64_t start_after_s) {
    memset(&names_unit_entry, 0, sizeof names_unit_entry);
    names_unit_entry.event_id[0] = 7u;
    names_unit_entry.state = EDITORIAL_POST_DRAFT;
    names_unit_entry.event_start_utc = NAMES_NOW + start_after_s;
    return &names_unit_entry;
}

static posting_content_event *names_unit_event(int64_t start_after_s, int64_t end_after_s) {
    posting_content_event *event = &names_unit_content.events[3];
    memset(event, 0, sizeof *event);
    event->event_id[0] = 7u;
    event->used = 1u;
    event->has_core = 1u;
    event->start_utc = NAMES_NOW + start_after_s;
    event->end_utc = NAMES_NOW + end_after_s;
    return event;
}

static void t_names_phase_asks_the_calendar_first(ctest_t *test) {
    const posts_entry *entry = names_unit_post(-3 * NAMES_DAY);
    posting_content_event *event = names_unit_event(100, 200);
    CHECK_EQ_U64(test, names_unit_phase(entry, NAMES_NOW), POSTING_PHASE_AHEAD);
    CHECK_EQ_U64(test, names_unit_phase(entry, NAMES_NOW + 100), POSTING_PHASE_BEGUN);
    CHECK_EQ_U64(test, names_unit_phase(entry, NAMES_NOW + 200), POSTING_PHASE_OVER);
    event->has_core = 0u;
    CHECK_EQ_U64(test, names_unit_phase(entry, NAMES_NOW), POSTING_PHASE_OVER);
    event->used = 0u;
    CHECK_EQ_U64(test, names_unit_phase(entry, NAMES_NOW), POSTING_PHASE_OVER);
}

static void t_names_a_moved_event_is_ahead_again(ctest_t *test) {
    const posts_entry *entry = names_unit_post(-3 * NAMES_DAY);
    (void)names_unit_event(-3 * NAMES_DAY, -2 * NAMES_DAY);
    CHECK_EQ_U64(test, names_unit_phase(entry, NAMES_NOW), POSTING_PHASE_OVER);
    (void)names_unit_event(NAMES_DAY, 2 * NAMES_DAY);
    CHECK_EQ_U64(test, names_unit_phase(entry, NAMES_NOW), POSTING_PHASE_AHEAD);
}

CTEST_SUITE("posting_view_phase",
            {"phase_asks_the_calendar_first", t_names_phase_asks_the_calendar_first},
            {"a_moved_event_is_ahead_again", t_names_a_moved_event_is_ahead_again})
