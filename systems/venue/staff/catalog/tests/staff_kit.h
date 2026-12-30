#ifndef SYSTEMS_VENUE_STAFF_CATALOG_TESTS_STAFF_KIT_H
#define SYSTEMS_VENUE_STAFF_CATALOG_TESTS_STAFF_KIT_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/rt/evcat/evcat.h"
#include "lib/rt/evdecl/evdecl.h"

enum { STAFF_KIT_CAP = 16384 };

typedef struct staff_kit_payload {
    unsigned char *bytes;
    uint32_t length;
} staff_kit_payload;

typedef struct staff_kit_slot {
    uint32_t record;
    uint16_t index;
    uint16_t reserved;
} staff_kit_slot;

__attribute__((warn_unused_result)) int64_t staff_kit_scalar_min(ev_scalar scalar);
__attribute__((warn_unused_result)) int64_t staff_kit_scalar_max(ev_scalar scalar);
__attribute__((warn_unused_result)) uint16_t staff_kit_index(const ev_entry *entry, const char *name);
__attribute__((warn_unused_result)) const ev_field *staff_kit_field(const ev_entry *entry, const char *name);
__attribute__((warn_unused_result)) const ev_entry *staff_kit_own_entry(uint16_t index);
__attribute__((warn_unused_result)) uint64_t staff_kit_tail_total(const ev_entry *entry, const unsigned char *bytes);
void staff_kit_baseline(const ev_entry *entry, staff_kit_payload *payload);
void staff_kit_set(staff_kit_payload *payload, const ev_entry *entry, uint16_t index, int64_t value);
void staff_kit_set_named(staff_kit_payload *payload, const ev_entry *entry, const char *name, int64_t value);
void staff_kit_set_records(staff_kit_payload *payload, const ev_entry *entry, uint32_t count);
void staff_kit_set_record_field(staff_kit_payload *payload, const ev_entry *entry, staff_kit_slot slot, int64_t value);
__attribute__((warn_unused_result)) evcat_validity staff_kit_judge(const ev_entry *entry, const staff_kit_payload *payload);
__attribute__((warn_unused_result)) evcat_validity staff_kit_with(const ev_entry *entry, const char *name, int64_t value);
__attribute__((warn_unused_result)) bool staff_kit_model_valid(const ev_entry *entry, const unsigned char *bytes, uint32_t length);
__attribute__((warn_unused_result)) uint32_t staff_kit_edges(const ev_entry *entry);
__attribute__((warn_unused_result)) uint32_t staff_kit_record_edges(const ev_entry *entry);

#endif
