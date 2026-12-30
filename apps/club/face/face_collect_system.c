#include "apps/club/face/face_collect_system.h"

#include <stddef.h>

#include "apps/club/face/looks.h"

typedef struct system_way {
    const face_look *look;
    void (*fill)(rows *builder, const system_card_facts *facts);
} system_way;

typedef struct system_subject {
    const system_way *way;
    const system_card_facts *facts;
} system_subject;

static const system_way system_ways[] = {
    {&club_look_system_now, system_card_now},
    {&club_look_system_requests, system_card_requests},
    {&club_look_system_outside, system_card_outside},
    {&club_look_system_room, system_card_room},
    {&club_look_system_slowest, system_card_slowest},
    {&club_look_system_tables, system_card_tables},
};

static const system_way *system_way_of(const face_look *look) {
    for (size_t index = 0; index < sizeof system_ways / sizeof system_ways[0]; index++) {
        if (system_ways[index].look == look) return &system_ways[index];
    }
    return NULL;
}

bool face_is_system(const face_look *look) { return system_way_of(look) != NULL; }

bool face_shows_system(const face_day_ask *ask) { return ask->owner && !ask->viewer && face_is_system(ask->look); }

static void system_fill(rows *builder, const void *subject) {
    const system_subject *told = subject;
    told->way->fill(builder, told->facts);
}

bool face_collect_system(const face_day_ask *ask, face_day_answer *answer) {
    const system_subject subject = {.way = system_way_of(ask->look), .facts = ask->system};
    const rows_reply reply = {.fill = system_fill, .subject = &subject};
    if (!face_shows_system(ask) || ask->system == NULL) return false;
    return rows_collect(&reply, answer->place, answer->capacity, &answer->bytes);
}
