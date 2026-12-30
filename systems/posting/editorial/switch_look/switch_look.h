#ifndef SYSTEMS_POSTING_EDITORIAL_SWITCH_LOOK_SWITCH_LOOK_H
#define SYSTEMS_POSTING_EDITORIAL_SWITCH_LOOK_SWITCH_LOOK_H

#include <stdbool.h>
#include <stdint.h>

#include "systems/posting/editorial/goes_out/goes_out.h"
#include "systems/posting/shared/posting_zone/posting_zone.h"
#include "systems/posting/shared/switch_list/switch_list.h"

enum { SWITCH_LOOK_MOST = 128 };

typedef struct switch_look_ask {
    const goes_out_facts *goes;
    const posting_zone_setting *zone;
    const char *tool;
    core_str_t code;
    uint32_t from;
    uint8_t channel;
    uint8_t has_code;
    uint8_t reserved[2];
} switch_look_ask;

__attribute__((warn_unused_result)) bool switch_look_agrees(const switch_look_ask *ask, switch_list_text *text, switch_list_sum *sum);

#endif
