#include "apps/club/face/looks.h"
#include "apps/club/face/system/system_card.h"

const face_look club_look_system_now = {.read = "system.now", .thing = &system_card_now_table, .way = FACE_COLLECT, .class = FACE_QUIET};

const face_look club_look_system_requests = {.read = "system.requests", .thing = &system_card_requests_table, .way = FACE_COLLECT, .class = FACE_QUIET};

const face_look club_look_system_outside = {.read = "system.outside", .thing = &system_card_outside_table, .way = FACE_COLLECT, .class = FACE_QUIET};

const face_look club_look_system_room = {.read = "system.room", .thing = &system_card_room_table, .way = FACE_COLLECT, .class = FACE_QUIET};

const face_look club_look_system_slowest = {.read = "system.slowest", .thing = &system_card_slowest_table, .way = FACE_COLLECT, .class = FACE_QUIET};

const face_look club_look_system_tables = {.read = "system.tables", .thing = &system_card_tables_table, .way = FACE_COLLECT, .class = FACE_QUIET};
