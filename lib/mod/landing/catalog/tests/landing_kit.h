#ifndef LIB_MOD_LANDING_CATALOG_TESTS_LANDING_KIT_H
#define LIB_MOD_LANDING_CATALOG_TESTS_LANDING_KIT_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/mod/landing/catalog/landing_catalog.h"
#include "lib/rt/evcontract/evcontract.h"

enum { LANDING_KIT_ENTRIES = 33, LANDING_KIT_BYTES = 4608, LANDING_KIT_LINES = 1728 };

typedef enum { LANDING_KIT_NOTHING = 0, LANDING_KIT_STORY, LANDING_KIT_EMPTY, LANDING_KIT_HOLDS, LANDING_KIT_OTHER, LANDING_KIT_RECORD } landing_kit_kind;

typedef struct landing_kit_record {
    uint64_t number;
    uint32_t entry;
    uint32_t length;
    unsigned char bytes[LANDING_KIT_BYTES];
} landing_kit_record;

typedef struct landing_kit_line {
    landing_kit_kind kind;
    uint32_t story;
    uint32_t entry;
    uint64_t number;
    ev_bytes payload;
    core_str_t text;
} landing_kit_line;

typedef struct landing_kit_log {
    uint32_t count;
    landing_kit_line lines[LANDING_KIT_LINES];
} landing_kit_log;

__attribute__((warn_unused_result)) const landing_kit_log *landing_kit_stories(void);
__attribute__((warn_unused_result)) bool landing_kit_read(core_str_t line, landing_kit_record *record);
__attribute__((warn_unused_result)) bool landing_kit_sound(uint32_t entry, ev_bytes payload);
__attribute__((warn_unused_result)) bool landing_kit_valid(uint32_t entry, ev_bytes payload);
__attribute__((warn_unused_result)) bool landing_kit_crosses(const ev_entry *entry);
__attribute__((warn_unused_result)) uint32_t landing_kit_width(ev_scalar scalar);
void landing_kit_put(unsigned char *place, uint32_t width, uint64_t value);
void landing_kit_forget(void);

#endif
