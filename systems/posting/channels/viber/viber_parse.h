#ifndef SYSTEMS_POSTING_CHANNELS_VIBER_VIBER_PARSE_H
#define SYSTEMS_POSTING_CHANNELS_VIBER_VIBER_PARSE_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/rt/evdecl/evdecl.h"
#include "systems/posting/channels/viber/viber_types.h"

enum {
    VIBER_PARSE_SCRATCH_BYTES = 1024
};

typedef struct viber_parse_scratch {
    _Alignas(16) unsigned char bytes[VIBER_PARSE_SCRATCH_BYTES];
} viber_parse_scratch;

extern const ev_module viber_2_module;

void viber_parse_body(core_str_t body, viber_parse_scratch *scratch, viber_parsed *out_parsed);
void viber_parse_answered(const outcall_answered *event, core_str_t body, viber_parse_scratch *scratch,
                          outcall_result *out_result);

#endif
