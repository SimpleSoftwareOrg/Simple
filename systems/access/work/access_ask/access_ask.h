#ifndef SYSTEMS_ACCESS_WORK_ACCESS_ASK_ACCESS_ASK_H
#define SYSTEMS_ACCESS_WORK_ACCESS_ASK_ACCESS_ASK_H

#include "lib/rt/evdecl/evdecl.h"
#include "lib/view/acttable/acttable.h"
#include "lib/view/declare/declare.h"
#include "systems/access/work/catalog/access_work_catalog.h"

enum { ACCESS_ASK_ARENA_BYTES = 262144, ACCESS_ASK_TEXT_BYTES = 4096, ACCESS_ASK_ROWS = ACCESS_TOOL_COUNT + 5 };

typedef struct access_ask_scratch {
    _Alignas(16) unsigned char arena[ACCESS_ASK_ARENA_BYTES];
    char text[ACCESS_ASK_TEXT_BYTES];
} access_ask_scratch;

_Static_assert(sizeof(access_ask_scratch) == 266240, "the scratch is 266,240 bytes");
_Static_assert(ACCESS_ASK_TEXT_BYTES <= ACCESS_ANSWERED_TEXT_MOST, "the reader's text fits behind the answer");
_Static_assert(ACCESS_TOOL_COUNT == 21, "there are 21 tools");

extern const ev_module access_ask_module;
extern const declare_table access_ask_table;
extern const acttable access_ask_rights;

#endif
