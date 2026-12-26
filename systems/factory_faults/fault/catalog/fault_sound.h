#ifndef SYSTEMS_FACTORY_FAULTS_FAULT_CATALOG_FAULT_SOUND_H
#define SYSTEMS_FACTORY_FAULTS_FAULT_CATALOG_FAULT_SOUND_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "systems/factory_faults/fault/catalog/fault_catalog.h"

bool fault_kind_number(core_str_t name, uint64_t *kind);
bool fault_check_number(core_str_t name, uint64_t *check);
bool fault_answer_is_test(uint8_t answer);
bool fault_sound(const ev_entry *entry, const unsigned char *payload, uint32_t bytes);

#endif
