#include "apps/club/face/face_collect_system.h"

#include <stddef.h>

#include "apps/club/face/looks.h"

typedef struct system_subject {
    const face_look *look;
    const system_card_facts *facts;
} system_subject;

static const face_look *const system_looks[] = {&club_look_system_now,  &club_look_system_requests, &club_look_system_outside,
                                                &club_look_system_room, &club_look_system_slowest,  &club_look_system_tables};

bool face_is_system(const face_look *look) {
    for (size_t index = 0; index < sizeof system_looks / sizeof system_looks[0]; index++) {
        if (system_looks[index] == look) return true;
    }
    return false;
}

bool face_shows_system(const face_day_ask *ask) { return ask->owner && !ask->viewer && face_is_system(ask->look); }

static void system_fill(rows *builder, const void *subject) {
    const system_subject *told = subject;
    if (told->look == &club_look_system_now) system_card_now(builder, told->facts);
    if (told->look == &club_look_system_requests) system_card_requests(builder, told->facts);
    if (told->look == &club_look_system_outside) system_card_outside(builder, told->facts);
    if (told->look == &club_look_system_room) system_card_room(builder, told->facts);
    if (told->look == &club_look_system_slowest) system_card_slowest(builder, told->facts);
    if (told->look == &club_look_system_tables) system_card_tables(builder, told->facts);
}

bool face_collect_system(const face_day_ask *ask, face_day_answer *answer) {
    const system_subject subject = {.look = ask->look, .facts = ask->system};
    const rows_reply reply = {.fill = system_fill, .subject = &subject};
    if (!face_shows_system(ask) || ask->system == NULL) return false;
    return rows_collect(&reply, answer->place, answer->capacity, &answer->bytes);
}
