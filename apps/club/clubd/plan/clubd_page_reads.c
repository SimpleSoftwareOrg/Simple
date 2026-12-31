#include "apps/club/clubd/plan/clubd_page_reads.h"

#include <stddef.h>
#include <string.h>

#include "apps/club/app/club_app.h"
#include "apps/club/app/club_screens.h"

enum { READ_NIGHTS = 0, READ_SHIFTS = 1 };

static const char CLUBD_PAGE_LATER[] = "later";
static const screendoc_argument clubd_page_nights_asks[] = {{.name = CLUBD_PAGE_LATER, .least = 0, .most = 1}};

static const screendoc_read clubd_page_read_rows[CLUBD_PAGE_READS] = {
    [READ_NIGHTS] = {.name = "calendar.upcoming", .table = &calendar_view_upcoming_table, .says = "title", .arguments = clubd_page_nights_asks,
                     .argument_count = 1},
    [READ_SHIFTS] = {.name = "shifts.mine", .table = &view_shifts_mine_table, .says = "title"},
};

const screendoc_rules clubd_page_rules = {.reads = clubd_page_read_rows, .read_count = CLUBD_PAGE_READS};

typedef struct reads_home {
    const char *state;
    uint16_t system;
} reads_home;

static const reads_home reads_homes[] = {
    {"venue.people", CLUB_VENUE},           {"people.owners", CLUB_VENUE}, {"venue.calendar", CLUB_VENUE},
    {"venue.calendar_content", CLUB_VENUE}, {"staff.roster", CLUB_VENUE},  {"pos.menu", CLUB_MONEY},
    {"money.sales_shared", CLUB_MONEY}, {"money.bank", CLUB_MONEY}, {"money.costs", CLUB_MONEY}, {"money.venue", CLUB_MONEY},
    {"recipes.book", CLUB_TRADE},           {"house.roles", CLUB_HOUSE},   {"knowhow.book", CLUB_HOUSE},
    {"supply.book", CLUB_TRADE},            {"supply.nights", CLUB_TRADE}, {"recipes.sold", CLUB_TRADE},
    {"mix.book", CLUB_TRADE},               {"mix.entries", CLUB_TRADE},   {"mix.schemes", CLUB_TRADE},
    {"mix.free", CLUB_TRADE},
    {"knowhow.text", CLUB_HOUSE},           {"knowhow.receipts", CLUB_HOUSE},
    {"editorial.posts", CLUB_POSTING},
    {"editorial.publications", CLUB_POSTING},
    {"editorial.drafting", CLUB_POSTING},
    {"editorial.posting_alerts", CLUB_POSTING},
    {"editorial.pub_marks", CLUB_POSTING},
    {"posting.content", CLUB_POSTING},
    {"editorial.pub_follow", CLUB_POSTING},
    {"editorial.rules", CLUB_POSTING},
    {"editorial.week_batch", CLUB_POSTING},
    {"editorial.schedule", CLUB_POSTING},
    {"editorial.posting_view_messages", CLUB_POSTING},
    {"editorial.setup_owners", CLUB_POSTING},
    {"editorial.posting_access", CLUB_POSTING},
    {"screenbook.book", CLUB_SCREENS},
    {"channels.keys", CLUB_POSTING},        {"channels.sync", CLUB_POSTING}, {"editorial.notices", CLUB_POSTING},
    {"notify.watch", CLUB_FRONT},           {"outside.status", CLUB_OUTSIDE},
};

static const reads_home *reads_home_of(const char *state) {
    for (size_t index = 0; index < sizeof reads_homes / sizeof reads_homes[0]; index++) {
        if (strcmp(reads_homes[index].state, state) == 0) return &reads_homes[index];
    }
    return NULL;
}

uint32_t clubd_page_home(const char *state) {
    const reads_home *home = reads_home_of(state);
    return home == NULL ? 0 : UINT32_C(1) << home->system;
}

const void *clubd_page_state(const root_page_ports *ports, const char *name, size_t bytes) {
    const reads_home *home = reads_home_of(name);
    uint32_t found = 0;
    if (home == NULL || ports == NULL) return NULL;
    const void *state = ports->state(ports->context, home->system, name, &found);
    return found == bytes ? state : NULL;
}

const void *clubd_page_counted(const root_page_ports *ports, uint32_t homes, const char *name, size_t bytes) {
    return (homes & clubd_page_home(name)) == 0 ? NULL : clubd_page_state(ports, name, bytes);
}

uint64_t clubd_page_store(const root_page_ports *ports, uint32_t homes) {
    uint64_t events = 0;
    for (uint16_t system = 0; system < CLUB_SYSTEMS; system++) {
        if ((homes >> system & 1) != 0) events += ports->events(ports->context, system);
    }
    return events;
}

const venue_people_people *clubd_page_people(const root_page_ports *ports) {
    return clubd_page_state(ports, "venue.people", sizeof(venue_people_people));
}

const people_owners *clubd_page_owners(const root_page_ports *ports) {
    return clubd_page_state(ports, "people.owners", sizeof(people_owners));
}

static uint32_t reads_owner(const people_owners *owners, const venue_people_people *people, uint32_t place) {
    uint32_t person;
    if (owners == NULL || people == NULL || place >= owners->count || place >= PEOPLE_OWNERS_MAX) return 0;
    if (owners->email_bytes[place] > PEOPLE_EMAIL_MAX) return 0;
    person = venue_people_by_email(people, (core_str_t){owners->email[place], owners->email_bytes[place]});
    return venue_people_active(people, person) ? person : 0;
}

uint32_t clubd_page_owner(const root_page_ports *ports, uint32_t place) {
    return reads_owner(clubd_page_owners(ports), clubd_page_people(ports), place);
}

static bool reads_is_owner(const root_page_ports *ports, const venue_people_people *people, uint32_t person) {
    const people_owners *owners = clubd_page_owners(ports);
    for (uint32_t place = 0; place < PEOPLE_OWNERS_MAX; place++) {
        if (person != 0 && reads_owner(owners, people, place) == person) return true;
    }
    return false;
}

bool clubd_page_is_owner(const root_page_ports *ports, uint32_t person) {
    return reads_is_owner(ports, clubd_page_people(ports), person);
}

pageserve_person clubd_page_person_of(const root_page_ports *ports, core_str_t email) {
    const venue_people_people *people = clubd_page_people(ports);
    uint32_t number = venue_people_by_email(people, email);
    if (number != 0 && venue_people_active(people, number)) return (pageserve_person){.number = number, .standing = PAGESERVE_KNOWN};
    return (pageserve_person){.standing = PAGESERVE_NOBODY};
}

bool clubd_page_has_owner(const root_page_ports *ports) {
    const people_owners *owners = clubd_page_owners(ports);
    return owners != NULL && owners->count > 0;
}

bool clubd_page_rights(const root_page_ports *ports, uint32_t person, may_person *rights) {
    const venue_people_people *people = clubd_page_people(ports);
    *rights = (may_person){.person = person};
    if (person == 0 || !venue_people_active(people, person)) return false;
    rights->flags = reads_is_owner(ports, people, person) ? MAY_IS_ACTIVE | MAY_IS_OWNER : MAY_IS_ACTIVE;
    return true;
}

bool clubd_page_evening_over(clubd_page_reads_room *room, int64_t now_utc) {
    calendar_view_upcoming_read read = {.calendar = clubd_page_state(room->ports, "venue.calendar", sizeof(venue_calendar_calendar)),
                                        .scratch = &room->nights, .now_utc = now_utc};
    return calendar_view_evening_over(&read);
}

static uint8_t clubd_page_days(const pagelook_source *source) {
    int64_t later = 0;
    if (!json_get_i64(json_obj_get(source->arguments, core_str_from_cstr(CLUBD_PAGE_LATER)), &later)) return CALENDAR_VIEW_EVERY_DAY;
    return later == 0 ? CALENDAR_VIEW_THIS_DAY : CALENDAR_VIEW_LATER_DAYS;
}

static bool clubd_page_nights(clubd_page_reads_room *room, const pagelook_ask *ask, const pagelook_source *source, pagelook_answer *answer) {
    uint32_t shown = source->rows < CALENDAR_VIEW_LIMIT_MAX ? source->rows : CALENDAR_VIEW_LIMIT_MAX;
    calendar_view_upcoming_read read = {.calendar = clubd_page_state(room->ports, "venue.calendar", sizeof(venue_calendar_calendar)),
                                        .scratch = &room->nights,
                                        .now_utc = ask->now_utc,
                                        .rows = shown & UINT8_MAX,
                                        .days = clubd_page_days(source)};
    if (source->after.len > 0) answer->gone = !calendar_view_upcoming_before(&read, source->after, &read.before);
    answer->before = read.before;
    return calendar_view_upcoming_collect(&read, answer->place, answer->capacity, &answer->bytes);
}

static bool clubd_page_shifts(clubd_page_reads_room *room, const pagelook_ask *ask, uint32_t rows, pagelook_answer *answer) {
    view_shifts_mine_read read = {.roster = clubd_page_state(room->ports, "staff.roster", sizeof(shifts_roster)),
                                  .calendar = clubd_page_state(room->ports, "venue.calendar", sizeof(venue_calendar_calendar)),
                                  .people = clubd_page_people(room->ports),
                                  .scratch = &room->shifts,
                                  .now_utc = ask->now_utc,
                                  .person = ask->number,
                                  .rows = rows};
    return view_shifts_mine_collect(&read, answer->place, answer->capacity, &answer->bytes);
}

pagelook_state clubd_page_read(clubd_page_reads_room *room, const pagelook_ask *ask, const pagelook_source *source, pagelook_answer *answer) {
    bool whole = false;
    if (source->read == &clubd_page_read_rows[READ_NIGHTS]) whole = clubd_page_nights(room, ask, source, answer);
    if (source->read == &clubd_page_read_rows[READ_SHIFTS]) whole = clubd_page_shifts(room, ask, source->rows, answer);
    return whole ? PAGELOOK_READ : PAGELOOK_FAILED;
}
