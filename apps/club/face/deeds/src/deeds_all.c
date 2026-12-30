#include "apps/club/face/deeds/deeds_all.h"

const face_deed_exact club_deeds_exact[CLUB_DEEDS_EXACT] = {
    {.action = "inbox.dismiss", .argument = "thread_id"}, {.action = "inbox.dismiss", .argument = "message_id"},
    {.action = "inbox.seen", .argument = "thread_id"},    {.action = "inbox.seen", .argument = "message_id"},
    {.action = "shifts.remove", .argument = "event_id"},  {.action = "shifts.remove", .argument = "position"},
    {.action = "shifts.remove", .argument = "slot"},
};

static const face_deed *const club_deed_parts[] = {club_deeds_rest};
static const size_t club_deed_counts[] = {CLUB_DEEDS_REST};

const face_deeds club_deeds = {
    .parts = club_deed_parts, .part_counts = club_deed_counts, .part_count = sizeof club_deed_parts / sizeof club_deed_parts[0]};
