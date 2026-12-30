#include "apps/club/clubd/press_ask/src/press_ask_internal.h"

#include "apps/club/app/club_app.h"
#include "apps/club/face/face_collect_posts.h"
#include "systems/posting/editorial/posting_ask/posting_ask.h"
#include "systems/posting/editorial/posting_rights/posting_rights.h"
#include "systems/venue/people/people/people.h"
#include "systems/venue/shared/venue_people/venue_people.h"

static const void *press_ask_state_of(const root_page_ports *ports, uint16_t system, const char *name, uint32_t expected) {
    uint32_t bytes = 0;
    const void *state = ports == NULL ? NULL : ports->state(ports->context, system, name, &bytes);
    return bytes == expected ? state : NULL;
}

typedef struct press_ask_named_from {
    const root_page_ports *ports;
} press_ask_named_from;

static const void *press_ask_named(void *context, const char *name, size_t bytes) {
    const press_ask_named_from *named = context;
    return bytes > UINT32_MAX ? NULL : press_ask_state_of(named->ports, CLUB_POSTING, name, bytes & UINT32_MAX);
}

bool press_ask_load_facts(const root_page_ports *ports, int64_t now_utc, posting_view_facts *facts) {
    press_ask_named_from named = {.ports = ports};
    const face_day_from from = {.context = &named, .state = press_ask_named};
    return ports != NULL && face_posts_facts(&from, now_utc, facts);
}

static uint32_t press_ask_owner_at(const people_owners *owners, const venue_people_people *people, uint32_t place) {
    core_str_t email;
    uint32_t found;
    if (place >= owners->count || place >= PEOPLE_OWNERS_MAX || owners->email_bytes[place] > PEOPLE_EMAIL_MAX) return 0;
    email = (core_str_t){.ptr = owners->email[place], .len = owners->email_bytes[place]};
    found = venue_people_by_email(people, email);
    return venue_people_active(people, found) ? found : 0;
}

static bool press_ask_is_owner(const root_page_ports *ports, uint32_t person) {
    const people_owners *owners = press_ask_state_of(ports, CLUB_VENUE, "people.owners", sizeof(people_owners));
    const venue_people_people *people = press_ask_state_of(ports, CLUB_VENUE, "venue.people", sizeof(venue_people_people));
    if (owners == NULL || people == NULL || person == 0 || !venue_people_active(people, person)) return false;
    for (uint32_t place = 0; place < PEOPLE_OWNERS_MAX; place++) {
        if (press_ask_owner_at(owners, people, place) == person) return true;
    }
    return false;
}

bool press_ask_visible(const root_page_ports *ports, uint32_t person) {
    const posting_ask_access *access = press_ask_state_of(ports, CLUB_POSTING, "editorial.posting_access", sizeof(posting_ask_access));
    if (access == NULL || !press_ask_is_owner(ports, person)) return false;
    return posting_ask_role_of(access, person) >= POSTING_ROLE_READER;
}
