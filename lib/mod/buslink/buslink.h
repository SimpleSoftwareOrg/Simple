#ifndef LIB_MOD_BUSLINK_BUSLINK_H
#define LIB_MOD_BUSLINK_BUSLINK_H

#include "lib/mod/buslink/catalog/buslink_catalog.h"
#include "lib/mod/buslink/catalog/buslink_ways.h"
#include "lib/rt/evdecl/evdecl.h"

typedef struct buslink_state {
    buslink_ways ways;
} buslink_state;

_Static_assert(sizeof(buslink_state) == sizeof(buslink_ways), "the table and the ways are the whole state");

extern const ev_module buslink_module;

#endif
