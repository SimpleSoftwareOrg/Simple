#ifndef LIB_MOD_BUSLINK_CATALOG_BUSLINK_CATALOG_H
#define LIB_MOD_BUSLINK_CATALOG_BUSLINK_CATALOG_H

#include <stddef.h>
#include <stdint.h>

#include "lib/rt/evdecl/evdecl.h"

enum { BUSLINK_ARRIVED_BYTES = 48, BUSLINK_EVENT_MOST = 65448, BUSLINK_HOLE_BYTES = 32, BUSLINK_REFUSED_BYTES = 32, BUSLINK_PEER_BYTES = 16 };

enum { BUSLINK_REFUSED_NO_ROW = 1, BUSLINK_REFUSED_LENGTH = 2, BUSLINK_REFUSED_NO_PLACE = 3, BUSLINK_REFUSED_NO_SLOT = 4 };

enum { BUSLINK_PEER_REACHABLE = 1, BUSLINK_PEER_LOST = 2 };

typedef struct buslink_arrived {
    uint32_t list;
    uint16_t system;
    uint16_t kind;
    uint64_t seq;
    uint64_t before;
    uint32_t writer;
    uint32_t bytes;
    int64_t time_us;
    uint32_t cluster;
    uint32_t spare;
} buslink_arrived;

typedef struct buslink_hole {
    uint32_t list;
    uint16_t system;
    uint16_t spare;
    uint64_t last;
    uint64_t before;
    uint64_t seq;
} buslink_hole;

typedef struct buslink_refused {
    uint32_t list;
    uint16_t system;
    uint16_t kind;
    uint64_t seq;
    uint32_t writer;
    uint32_t bytes;
    uint8_t reason;
    uint8_t spare_bytes[3];
    uint32_t spare;
} buslink_refused;

typedef struct buslink_peer {
    uint32_t list;
    uint8_t state;
    uint8_t spare_byte;
    uint16_t spare;
    int64_t since_us;
} buslink_peer;

_Static_assert(sizeof(buslink_arrived) == BUSLINK_ARRIVED_BYTES, "buslink.arrived has a 48-byte fixed part");
_Static_assert(sizeof(buslink_hole) == BUSLINK_HOLE_BYTES, "buslink.hole is 32 bytes");
_Static_assert(sizeof(buslink_refused) == BUSLINK_REFUSED_BYTES, "buslink.refused is 32 bytes");
_Static_assert(sizeof(buslink_peer) == BUSLINK_PEER_BYTES, "buslink.peer is 16 bytes");
_Static_assert(BUSLINK_ARRIVED_BYTES + BUSLINK_EVENT_MOST <= EV_MAX_PAYLOAD_BYTES, "the largest buslink.arrived is an event");
_Static_assert(offsetof(buslink_arrived, system) == 4, "buslink.arrived.system is at 4");
_Static_assert(offsetof(buslink_arrived, kind) == 6, "buslink.arrived.kind is at 6");
_Static_assert(offsetof(buslink_arrived, seq) == 8, "buslink.arrived.seq is at 8");
_Static_assert(offsetof(buslink_arrived, before) == 16, "buslink.arrived.before is at 16");
_Static_assert(offsetof(buslink_arrived, writer) == 24, "buslink.arrived.writer is at 24");
_Static_assert(offsetof(buslink_arrived, bytes) == 28, "buslink.arrived.bytes is at 28");
_Static_assert(offsetof(buslink_arrived, time_us) == 32, "buslink.arrived.time_us is at 32");
_Static_assert(offsetof(buslink_arrived, cluster) == 40, "buslink.arrived.cluster is at 40");

extern const ev_entry buslink_arrived_entry;
extern const ev_entry buslink_hole_entry;
extern const ev_entry buslink_refused_entry;
extern const ev_entry buslink_peer_entry;
extern const ev_catalog buslink_library;

#endif
