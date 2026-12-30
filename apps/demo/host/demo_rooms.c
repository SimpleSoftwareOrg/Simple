#include "apps/demo/host/demo_rooms.h"

enum {
    ROOM_PAGE = 4096,
    ROOM_STATE_BYTES = 8388608,
    ROOM_TABLE_BYTES = 1048576,
    ROOM_BUFFER_BYTES = 5242880,
    ROOM_SCRATCH_BYTES = 2097152,
    ROOM_PLAN_KINDS = 512,
    ROOM_PLAN_REFS = 1024,
    ROOM_PLAN_INSTANCES = 64
};

typedef struct demo_room {
    _Alignas(ROOM_PAGE) unsigned char states[ROOM_STATE_BYTES];
    _Alignas(ROOM_PAGE) unsigned char tables[ROOM_TABLE_BYTES];
    _Alignas(ROOM_PAGE) unsigned char buffers[ROOM_BUFFER_BYTES];
    _Alignas(ROOM_PAGE) unsigned char scratch[ROOM_SCRATCH_BYTES];
    _Alignas(ROOM_PAGE) evplan_kind kinds[ROOM_PLAN_KINDS];
    evplan_ref refs[ROOM_PLAN_REFS];
    evplan_instance instances[ROOM_PLAN_INSTANCES];
} demo_room;

typedef struct demo_page_place {
    _Alignas(ROOM_PAGE) unsigned char bytes[ROOM_PAGE];
} demo_page_place;

static demo_page_place page_places[DEMO_ROOMS];
static demo_room first;
static demo_room second;

const evseat_room demo_rooms[DEMO_ROOMS] = {
    {.states = first.states, .state_bytes = ROOM_STATE_BYTES, .tables = first.tables, .table_bytes = ROOM_TABLE_BYTES,
     .plan = {.kinds = first.kinds, .kind_cap = ROOM_PLAN_KINDS, .refs = first.refs, .ref_cap = ROOM_PLAN_REFS,
              .instances = first.instances, .instance_cap = ROOM_PLAN_INSTANCES},
     .memory = {.bytes = first.buffers, .size = ROOM_BUFFER_BYTES}, .scratch = first.scratch,
     .scratch_bytes = ROOM_SCRATCH_BYTES, .states_are_zero = true},
    {.states = second.states, .state_bytes = ROOM_STATE_BYTES, .tables = second.tables, .table_bytes = ROOM_TABLE_BYTES,
     .plan = {.kinds = second.kinds, .kind_cap = ROOM_PLAN_KINDS, .refs = second.refs, .ref_cap = ROOM_PLAN_REFS,
              .instances = second.instances, .instance_cap = ROOM_PLAN_INSTANCES},
     .memory = {.bytes = second.buffers, .size = ROOM_BUFFER_BYTES}, .scratch = second.scratch,
     .scratch_bytes = ROOM_SCRATCH_BYTES, .states_are_zero = true},
};

const rootload_pages demo_room_pages[DEMO_ROOMS] = {{&first, sizeof first}, {&second, sizeof second}};
const rootload_pages demo_page_rooms[DEMO_ROOMS] = {{&page_places[0], sizeof page_places[0]}, {&page_places[1], sizeof page_places[1]}};
