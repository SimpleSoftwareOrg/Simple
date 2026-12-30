#ifndef SYSTEMS_OUTSIDE_ICASH_ICASH_PARSE_LINES_ICASH_PARSE_LINES_H
#define SYSTEMS_OUTSIDE_ICASH_ICASH_PARSE_LINES_ICASH_PARSE_LINES_H

#include <stdint.h>

#include "lib/rt/evdecl/evdecl.h"
#include "systems/outside/icash/icash_lines/icash_lines.h"

enum {
    ICASH_PARSE_LINES_GOS = 4,
    ICASH_PARSE_LINES_SERVICE = 1,
    ICASH_PARSE_LINES_UTC_OFFSET_S = 7200,
    ICASH_PARSE_LINES_DRIVER_ANSWERED = 0,
    ICASH_PARSE_LINES_HTTP_OK = 200,
    ICASH_PARSE_LINES_HEAD_BYTES = 32,
    ICASH_PARSE_LINES_LINE_BYTES = 36,
    ICASH_PARSE_LINES_PARTS = 2
};

typedef struct icash_parse_lines_go {
    uint64_t seq;
    uint32_t receipt;
    uint8_t open;
    uint8_t reserved[3];
} icash_parse_lines_go;

typedef struct icash_parse_lines_gos {
    icash_parse_lines_go gos[ICASH_PARSE_LINES_GOS];
    uint32_t next;
    uint32_t emitted;
} icash_parse_lines_gos;

typedef struct icash_parse_lines_state {
    icash_parse_lines_gos gos;
} icash_parse_lines_state;

typedef struct icash_parse_lines_scratch {
    icash_lines_receipt receipt;
} icash_parse_lines_scratch;

_Static_assert(sizeof(icash_parse_lines_go) == 16, "a kept go is 16 bytes");
_Static_assert(sizeof(icash_parse_lines_gos) == 72, "icash.lines is 72 bytes");

extern const ev_module icash_parse_lines_module;

__attribute__((warn_unused_result)) const icash_parse_lines_go *icash_parse_lines_go_of(const icash_parse_lines_gos *gos, uint64_t seq);

#endif
