#ifndef LIB_RT_EVHOST_TESTS_VERSION_KIT_H
#define LIB_RT_EVHOST_TESTS_VERSION_KIT_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/rt/evhost/evhost.h"
#include "lib/rt/evhost/tests/kit.h"

enum { VERSION_FIRST = 0, VERSION_SECOND = 1, VERSION_THIRD = 2, VERSION_PROGRAMS = 3, VERSION_SYSTEMS = 2 };

extern const evhost_code version_kit_codes[VERSION_PROGRAMS][VERSION_SYSTEMS];

evhost_config version_kit_config(uint32_t program);
bool version_kit_run(const evhost_config *config, uint64_t value);
bool version_kit_craft(uint16_t system, uint16_t index);
bool version_kit_plain(const kit_record *record);
const ev_version *version_kit_behind(uint32_t index);
bool version_kit_explained(uint32_t from, uint32_t count);
bool version_kit_written_by(uint32_t from, uint32_t count, uint32_t program);
uint32_t version_kit_rows(uint16_t entries, uint16_t wanted);
bool version_kit_rename(uint16_t kind, uint16_t wanted);

#endif
