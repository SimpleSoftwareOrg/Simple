#include "apps/club/clubd/press_ask/src/press_ask_internal.h"

#include "apps/club/app/club_app.h"
#include "systems/posting/editorial/posting_rights/posting_rights.h"
#include "systems/venue/people/people/people.h"
#include "systems/venue/shared/venue_people/venue_people.h"

static const void *press_ask_state_of(evhost *host, uint16_t system, const char *name, uint32_t expected) {
    uint32_t bytes = 0;
    uint16_t selector = host == NULL ? EVHOST_NONE : evhost_selector(host, system, name);
    const void *state = selector == EVHOST_NONE ? NULL : evhost_state(host, system, selector, &bytes);
    return bytes == expected ? state : NULL;
}

static bool press_ask_load_first(evhost *host, posting_ask_facts *facts) {
    facts->access = press_ask_state_of(host, CLUB_POSTING, "editorial.posting_access", sizeof(posting_ask_access));
    facts->posts = press_ask_state_of(host, CLUB_POSTING, "editorial.posts", sizeof(posts_state));
    facts->pubs = press_ask_state_of(host, CLUB_POSTING, "editorial.publications", sizeof(publications_book));
    facts->drafting = press_ask_state_of(host, CLUB_POSTING, "editorial.drafting", sizeof(drafting_state));
    facts->rules = press_ask_state_of(host, CLUB_POSTING, "editorial.rules", sizeof(rules_state));
    facts->content = press_ask_state_of(host, CLUB_POSTING, "posting.content", sizeof(posting_content_state));
    return facts->access != NULL && facts->posts != NULL && facts->pubs != NULL && facts->drafting != NULL &&
           facts->rules != NULL && facts->content != NULL;
}

static bool press_ask_load_second(evhost *host, posting_ask_facts *facts) {
    facts->schedule = press_ask_state_of(host, CLUB_POSTING, "editorial.schedule", sizeof(schedule_state));
    facts->week_batch = press_ask_state_of(host, CLUB_POSTING, "editorial.week_batch", sizeof(week_batch_state));
    facts->follow = press_ask_state_of(host, CLUB_POSTING, "editorial.pub_follow", sizeof(pub_follow_state));
    facts->marks = press_ask_state_of(host, CLUB_POSTING, "editorial.pub_marks", sizeof(pub_marks_state));
    facts->alerts = press_ask_state_of(host, CLUB_POSTING, "editorial.posting_alerts", sizeof(posting_alerts_state));
    return facts->schedule != NULL && facts->week_batch != NULL && facts->follow != NULL && facts->marks != NULL &&
           facts->alerts != NULL;
}

bool press_ask_load_facts(evhost *host, posting_ask_facts *facts) {
    *facts = (posting_ask_facts){0};
    if (host == NULL || !press_ask_load_first(host, facts)) return false;
    return press_ask_load_second(host, facts);
}

static uint32_t press_ask_owner_at(const people_owners *owners, const venue_people_people *people, uint32_t place) {
    core_str_t email;
    uint32_t found;
    if (place >= owners->count || place >= PEOPLE_OWNERS_MAX || owners->email_bytes[place] > PEOPLE_EMAIL_MAX) return 0;
    email = (core_str_t){.ptr = owners->email[place], .len = owners->email_bytes[place]};
    found = venue_people_by_email(people, email);
    return venue_people_active(people, found) ? found : 0;
}

static bool press_ask_is_owner(evhost *host, uint32_t person) {
    const people_owners *owners = press_ask_state_of(host, CLUB_VENUE, "people.owners", sizeof(people_owners));
    const venue_people_people *people = press_ask_state_of(host, CLUB_VENUE, "venue.people", sizeof(venue_people_people));
    if (owners == NULL || people == NULL || person == 0 || !venue_people_active(people, person)) return false;
    for (uint32_t place = 0; place < PEOPLE_OWNERS_MAX; place++) {
        if (press_ask_owner_at(owners, people, place) == person) return true;
    }
    return false;
}

bool press_ask_visible(evhost *host, const posting_ask_facts *facts, uint32_t person) {
    if (facts == NULL || facts->access == NULL || !press_ask_is_owner(host, person)) return false;
    return posting_ask_role_of(facts->access, person) >= POSTING_ROLE_READER;
}
