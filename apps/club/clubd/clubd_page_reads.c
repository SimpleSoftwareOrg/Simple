#include "apps/club/clubd/clubd_page_reads.h"

#include <stddef.h>

#include "apps/club/app/club_app.h"
#include "systems/venue/calendar/calendar_view/calendar_view.h"
#include "systems/venue/staff/view_shifts/view_shifts.h"

enum { READ_TONIGHT = 0, READ_LATER = 1, READ_SHIFTS = 2 };

static const screendoc_read clubd_page_read_rows[CLUBD_PAGE_READS] = {
    [READ_TONIGHT] = {.name = "calendar.tonight", .table = &calendar_view_upcoming_table, .says = "title"},
    [READ_LATER] = {.name = "calendar.later", .table = &calendar_view_upcoming_table, .says = "title"},
    [READ_SHIFTS] = {.name = "shifts.mine", .table = &view_shifts_mine_table, .says = "title"},
};

const screendoc_rules clubd_page_rules = {.reads = clubd_page_read_rows, .read_count = CLUBD_PAGE_READS};

static calendar_view_scratch clubd_page_nights_scratch;
static view_shifts_scratch clubd_page_shifts_scratch;

static const void *clubd_page_state(const root_memory *memory, const char *name, size_t bytes) {
    uint32_t found = 0;
    uint16_t selector = evhost_selector(&memory->host, CLUB_VENUE, name);
    const void *state;
    if (selector == EVHOST_NONE) return NULL;
    state = evhost_state(&memory->host, CLUB_VENUE, selector, &found);
    return found == bytes ? state : NULL;
}

const venue_people_people *clubd_page_people(const root_memory *memory) {
    return clubd_page_state(memory, "venue.people", sizeof(venue_people_people));
}

const people_owners *clubd_page_owners(const root_memory *memory) {
    return clubd_page_state(memory, "people.owners", sizeof(people_owners));
}

uint32_t clubd_page_owner(const root_memory *memory, uint32_t place) {
    const people_owners *owners = clubd_page_owners(memory);
    const venue_people_people *people = clubd_page_people(memory);
    uint32_t person;
    if (owners == NULL || people == NULL || place >= owners->count || place >= PEOPLE_OWNERS_MAX) return 0;
    if (owners->email_bytes[place] > PEOPLE_EMAIL_MAX) return 0;
    person = venue_people_by_email(people, (core_str_t){owners->email[place], owners->email_bytes[place]});
    return venue_people_active(people, person) ? person : 0;
}

bool clubd_page_is_owner(const root_memory *memory, uint32_t person) {
    for (uint32_t place = 0; place < PEOPLE_OWNERS_MAX; place++) {
        if (person != 0 && clubd_page_owner(memory, place) == person) return true;
    }
    return false;
}

static bool clubd_page_nights(const root_memory *memory, const pagelook_ask *ask, const pagelook_source *source, pagelook_answer *answer) {
    uint32_t shown = source->rows < CALENDAR_VIEW_LIMIT_MAX ? source->rows : CALENDAR_VIEW_LIMIT_MAX;
    bool tonight = source->read == &clubd_page_read_rows[READ_TONIGHT];
    calendar_view_upcoming_read read = {.calendar = clubd_page_state(memory, "venue.calendar", sizeof(venue_calendar_calendar)),
                                        .scratch = &clubd_page_nights_scratch,
                                        .now_utc = ask->now_utc,
                                        .rows = shown & UINT8_MAX,
                                        .days = tonight ? CALENDAR_VIEW_THIS_DAY : CALENDAR_VIEW_LATER_DAYS};
    return calendar_view_upcoming_collect(&read, answer->place, answer->capacity, &answer->bytes);
}

static bool clubd_page_shifts(const root_memory *memory, const pagelook_ask *ask, uint32_t rows, pagelook_answer *answer) {
    view_shifts_mine_read read = {.roster = clubd_page_state(memory, "staff.roster", sizeof(shifts_roster)),
                                  .calendar = clubd_page_state(memory, "venue.calendar", sizeof(venue_calendar_calendar)),
                                  .people = clubd_page_people(memory),
                                  .scratch = &clubd_page_shifts_scratch,
                                  .now_utc = ask->now_utc,
                                  .person = ask->number,
                                  .rows = rows};
    return view_shifts_mine_collect(&read, answer->place, answer->capacity, &answer->bytes);
}

pagelook_state clubd_page_read(const root_memory *memory, const pagelook_ask *ask, const pagelook_source *source, pagelook_answer *answer) {
    bool whole = false;
    if (source->read == &clubd_page_read_rows[READ_SHIFTS]) {
        whole = clubd_page_shifts(memory, ask, source->rows, answer);
    } else {
        whole = clubd_page_nights(memory, ask, source, answer);
    }
    return whole ? PAGELOOK_READ : PAGELOOK_FAILED;
}
