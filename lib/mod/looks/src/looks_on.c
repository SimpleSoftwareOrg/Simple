#include <stddef.h>

#include "lib/mod/looks/src/looks_glue.h"
#include "lib/mod/looks/src/looks_inner.h"
#include "lib/view/sight/sight.h"

static const people_person *member_with(const people_members *members, uint32_t person) {
    for (uint32_t index = 0; person != 0u && index < members->count && index < PEOPLE_MOST; index++) {
        if (members->rows[index].person == person) return &members->rows[index];
    }
    return NULL;
}

static sight_asker asker_of(const people_members *members, const looks_asked *event) {
    sight_asker asker = {.person = event->person};
    const people_person *row = NULL;
    if (event->asker_class == LOOKS_ASKER_AGENT) asker.who = SIGHT_AGENT;
    if (event->asker_class != LOOKS_ASKER_PERSON) return asker;
    row = member_with(members, event->person);
    if (row != NULL) asker.who = row->owner != 0u ? SIGHT_OWNER : SIGHT_MEMBER;
    return asker;
}

static sight_answer seen_by(const people_members *members, const looks_asked *event) {
    sight_asker asker = asker_of(members, event);
    sight_thing content = {.kind = SIGHT_CONTENT, .with_reason = event->why >= LOOKS_FIND && event->why <= LOOKS_CHECK};
    return sight_see(&sight_first, &asker, &content);
}

static uint8_t answer_to(const ev_view *view, const looks_asked *event, int64_t time_us) {
    const people_members *members = looks_read_members(view);
    const looks_day *state = looks_read_day(view);
    sight_answer seen = SIGHT_NOT_AT_ALL;
    if (members == NULL || state == NULL) return LOOKS_REFUSED;
    seen = seen_by(members, event);
    if (seen == SIGHT_WITHOUT_CONTENT) return LOOKS_SHAPE_ONLY;
    if (seen != SIGHT_WHOLE || !looks_room_for(state, event->person, time_us)) return LOOKS_REFUSED;
    return LOOKS_OPENED;
}

void looks_on_asked(const ev_view *view, const ev_head *head, const looks_asked *event, ev_out *out) {
    looks_noted noted = {.asked = head->seq, .tap = event->tap, .event = event->event, .person = event->person,
                         .system = event->system, .kind = event->kind, .why = event->why};
    noted.answer = answer_to(view, event, head->time_us);
    (void)looks_emit_noted(out, &noted);
}
