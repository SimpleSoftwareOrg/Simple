#include <string.h>

#include "apps/club/app/club_posting.h"
#include "apps/club/app/tests/club_order_kit.h"
#include "lib/fmt/sha256/sha256.h"
#include "systems/posting/editorial/drafting/drafting.h"
#include "systems/posting/editorial/posts/posts.h"
#include "systems/posting/foreign/posting_foreign.h"
#include "systems/posting/shared/posting_content/posting_content.h"
#include "systems/venue/shared/venue_calendar/venue_calendar.h"

enum { CLUB_ORDER_SELECTORS = 128, CLUB_ORDER_STATES = 512, CLUB_ORDER_TIME_SLACK_S = 2 };

typedef struct club_order_search {
    uint16_t kind;
    uint32_t number;
    int64_t wall;
    bool found;
    uint32_t facts;
    uint64_t first_offset;
    uint64_t first_source;
    bool late;
} club_order_search;

static uint8_t club_order_hashes[CLUB_ORDER_STATES][32];
static uint32_t club_order_states;

static bool club_order_about(const rawfile_record *record, uint32_t number) {
    uint8_t event_id[16];
    club_order_id(event_id, number);
    return record->head.len >= sizeof event_id && memcmp(record->payload, event_id, sizeof event_id) == 0;
}

static bool club_order_calendar_fact(const rawfile_record *record) {
    return record->system == CLUB_POSTING + 1u && record->head.kind >= POSTING_FOREIGN_CALENDAR_EVENT_SET &&
           record->head.kind <= POSTING_FOREIGN_CALENDAR_EVENT_IMAGES_SET;
}

static bool club_order_look(void *context, const rawfile_record *record) {
    club_order_search *search = context;
    int64_t distance;
    if (!club_order_calendar_fact(record)) return true;
    search->facts++;
    if (record->head.kind != search->kind || !club_order_about(record, search->number)) return true;
    distance = record->head.time_us / 1000000 - search->wall;
    if (distance >= -CLUB_ORDER_TIME_SLACK_S && distance <= CLUB_ORDER_TIME_SLACK_S) search->found = true;
    if (search->first_offset != 0 && record->origin.seq < search->first_source) search->late = true;
    if (search->first_offset == 0) {
        search->first_offset = record->offset;
        search->first_source = record->origin.seq;
    }
    return true;
}

static club_order_search club_order_walk(uint16_t kind, uint32_t number, int64_t wall) {
    club_order_search search = {.kind = kind, .number = number, .wall = wall};
    if (hostsim_running(&club_sim_host)) return search;
    if (hostsim_records(&club_sim_host, club_order_look, &search) != RAWFILE_OK) search = (club_order_search){0};
    return search;
}

uint32_t club_order_posting_facts(void) {
    return club_order_walk(0, 0, 0).facts;
}

bool club_order_fact_timed(uint16_t kind, uint32_t number, int64_t wall) {
    return club_order_walk(kind, number, wall).found;
}

bool club_order_late_arrival(uint32_t number) {
    return club_order_walk(POSTING_FOREIGN_CALENDAR_EVENT_SET, number, 0).late;
}

static const venue_calendar_entry *club_order_truth(uint32_t number) {
    uint32_t bytes = 0;
    const venue_calendar_calendar *calendar = hostsim_state(&club_sim_host, CLUB_VENUE, "venue.calendar", &bytes);
    uint8_t event_id[16];
    club_order_id(event_id, number);
    return calendar == NULL ? NULL : venue_calendar_event(calendar, event_id);
}

static bool club_order_drafting_agrees(const uint8_t *event_id, const venue_calendar_entry *truth) {
    uint32_t bytes = 0;
    const drafting_state *state = hostsim_state(&club_sim_host, CLUB_POSTING, "editorial.drafting", &bytes);
    const drafting_event *event = state == NULL ? NULL : drafting_event_find(state, event_id);
    if (state == NULL) return false;
    if (truth == NULL) return event == NULL;
    return event != NULL && event->core.start_utc == truth->core.start_utc &&
           event->core.end_utc == truth->core.end_utc && event->core.status == truth->core.status;
}

static bool club_order_posts_agree(const uint8_t *event_id, const venue_calendar_entry *truth) {
    uint32_t bytes = 0;
    const posts_state *posts = hostsim_state(&club_sim_host, CLUB_POSTING, "editorial.posts", &bytes);
    int64_t end_utc = 0;
    if (posts == NULL) return false;
    if (truth == NULL) return !posting_event_times_end(&posts->times, event_id, &end_utc);
    return posting_event_times_end(&posts->times, event_id, &end_utc) && end_utc == truth->core.end_utc;
}

static const posting_content_event *club_order_content_event(const posting_content_state *state, const uint8_t *event_id) {
    for (uint32_t index = 0; index < POSTING_CONTENT_EVENTS_CAP; index++) {
        const posting_content_event *event = &state->events[index];
        if (event->used != 0 && memcmp(event->event_id, event_id, CALENDAR_ID_BYTES) == 0) return event;
    }
    return NULL;
}

static bool club_order_content_agrees(const uint8_t *event_id, const venue_calendar_entry *truth) {
    uint32_t bytes = 0;
    const posting_content_state *state = hostsim_state(&club_sim_host, CLUB_POSTING, "posting.content", &bytes);
    const posting_content_event *event = state == NULL ? NULL : club_order_content_event(state, event_id);
    if (state == NULL) return false;
    if (truth == NULL) return event == NULL || event->has_core == 0;
    return event != NULL && event->start_utc == truth->core.start_utc && event->end_utc == truth->core.end_utc &&
           event->status == truth->core.status;
}

bool club_order_agrees(uint32_t number) {
    const venue_calendar_entry *truth = club_order_truth(number);
    uint8_t event_id[16];
    club_order_id(event_id, number);
    if (truth == NULL && number != CLUB_ORDER_REMOVED) return false;
    return club_order_drafting_agrees(event_id, truth) && club_order_posts_agree(event_id, truth) &&
           club_order_content_agrees(event_id, truth);
}

static void club_order_take(const void *bytes, uint32_t size) {
    if (club_order_states >= CLUB_ORDER_STATES || !sha256_of(bytes, size, club_order_hashes[club_order_states])) return;
    club_order_states++;
}

static uint32_t club_order_snapshot(void) {
    uint16_t systems = club_sim_host.config.root->host->application->system_count;
    club_order_states = 0;
    for (uint16_t system = 0; system < systems; system++) {
        for (uint16_t selector = 0; selector < CLUB_ORDER_SELECTORS; selector++) {
            uint32_t size = 0;
            const void *bytes = evhost_state(&club_sim_host.memory.host, system, selector, &size);
            if (bytes == NULL) break;
            club_order_take(bytes, size);
        }
    }
    return club_order_states;
}

static bool club_order_fold(void) {
    const evhost_config *hosting = club_sim_host.config.root->host;
    evreplay_report report = {0};
    evreplay_config config = {.application = hosting->application,
                              .files = club_sim_host.config.data,
                              .file_name = core_str_from_cstr("events.raw"),
                              .guard = &club_sim_host.guard,
                              .tables = hosting->tables,
                              .memory = hosting->memory.bytes,
                              .memory_bytes = hosting->memory.size,
                              .scratch = hosting->scratch,
                              .scratch_bytes = hosting->scratch_bytes,
                              .group_bytes = hosting->group_bytes,
                              .window_bytes = hosting->window_bytes,
                              .fold_only = true};
    club_sim_host.guard.poisoned = false;
    return evreplay_run(&club_sim_host.replay, &config, &report) == EVREPLAY_SAME;
}

static uint32_t club_order_folded(void) {
    uint16_t systems = club_sim_host.config.root->host->application->system_count;
    club_order_states = 0;
    for (uint16_t system = 0; system < systems; system++) {
        for (uint16_t selector = 0; selector < CLUB_ORDER_SELECTORS; selector++) {
            uint32_t size = 0;
            const void *bytes = evreplay_state(&club_sim_host.replay, system, selector, &size);
            if (bytes == NULL) break;
            club_order_take(bytes, size);
        }
    }
    return club_order_states;
}

bool club_order_same_after_restart(void) {
    static uint8_t live[CLUB_ORDER_STATES][32];
    uint32_t count = club_order_snapshot();
    memcpy(live, club_order_hashes, sizeof live);
    if (count == 0 || count >= CLUB_ORDER_STATES || !club_sim_stopped() || !club_order_fold()) return false;
    if (club_order_folded() != count || memcmp(live, club_order_hashes, (size_t)count * 32u) != 0) return false;
    return club_sim_recovered() && club_sim_again();
}
