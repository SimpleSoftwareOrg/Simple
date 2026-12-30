#include "apps/club/host/club_rooms.h"

enum {
    ROOM_PAGE = 4096,
    ROOM_STATE_BYTES = 167772160,
    ROOM_TABLE_BYTES = 8388608,
    ROOM_BUFFER_BYTES = 16777216,
    ROOM_SCRATCH_BYTES = 8388608,
    ROOM_PAGES_BYTES = 25165824,
    ROOM_PLAN_KINDS = 2048,
    ROOM_PLAN_REFS = 4096,
    ROOM_PLAN_INSTANCES = 512,
    ROOM_HEADS = 1024
};

typedef struct club_room_bytes {
    _Alignas(ROOM_PAGE) unsigned char states[ROOM_STATE_BYTES];
    _Alignas(ROOM_PAGE) unsigned char tables[ROOM_TABLE_BYTES];
    _Alignas(ROOM_PAGE) unsigned char buffers[ROOM_BUFFER_BYTES];
    _Alignas(ROOM_PAGE) unsigned char scratch[ROOM_SCRATCH_BYTES];
    _Alignas(ROOM_PAGE) unsigned char pages[ROOM_PAGES_BYTES];
    _Alignas(ROOM_PAGE) evplan_kind kinds[ROOM_PLAN_KINDS];
    evplan_ref refs[ROOM_PLAN_REFS];
    evplan_instance instances[ROOM_PLAN_INSTANCES];
    evlink_head heads[ROOM_HEADS];
} club_room_bytes;

static club_room_bytes only;

const evseat_room club_room = {
    .states = only.states, .state_bytes = ROOM_STATE_BYTES, .tables = only.tables, .table_bytes = ROOM_TABLE_BYTES,
    .plan = {.kinds = only.kinds, .kind_cap = ROOM_PLAN_KINDS, .refs = only.refs, .ref_cap = ROOM_PLAN_REFS,
             .instances = only.instances, .instance_cap = ROOM_PLAN_INSTANCES},
    .memory = {.bytes = only.buffers, .size = ROOM_BUFFER_BYTES}, .scratch = only.scratch, .heads = only.heads,
    .scratch_bytes = ROOM_SCRATCH_BYTES, .head_cap = ROOM_HEADS, .states_are_zero = true};

const rootload_host club_host_rooms = {.program = "club_host", .room = &club_room, .page_room = only.pages,
                                       .page_room_bytes = ROOM_PAGES_BYTES};
