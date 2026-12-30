#ifndef SYSTEMS_FACTORY_FAULTS_FAULT_CATALOG_SRC_FAULT_RULES_H
#define SYSTEMS_FACTORY_FAULTS_FAULT_CATALOG_SRC_FAULT_RULES_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "systems/factory_faults/fault/catalog/fault_records.h"

typedef struct fault_teller {
    uint64_t run;
    uint32_t person;
    uint8_t said_by;
} fault_teller;

__attribute__((warn_unused_result)) bool fault_key_whole(const fault_key *key);
__attribute__((warn_unused_result)) bool fault_digest_set(const uint8_t digest[FAULT_DIGEST_BYTES]);
__attribute__((warn_unused_result)) bool fault_kind_named(uint64_t kind, core_str_t name);
__attribute__((warn_unused_result)) bool fault_teller_named(const fault_teller *teller);
__attribute__((warn_unused_result)) bool fault_guard_named(uint8_t answer, uint64_t check);
__attribute__((warn_unused_result)) bool fault_sight_fits(uint8_t answer, uint8_t sees);
__attribute__((warn_unused_result)) bool fault_end_fits(uint8_t asks, int64_t until_us);

__attribute__((warn_unused_result)) bool fault_kinded_holds(const unsigned char *payload, core_str_t tail);
__attribute__((warn_unused_result)) bool fault_answered_holds(const unsigned char *payload, core_str_t tail);
__attribute__((warn_unused_result)) bool fault_proven_holds(const unsigned char *payload, core_str_t tail);
__attribute__((warn_unused_result)) bool fault_excuse_wanted_holds(const unsigned char *payload, core_str_t tail);
__attribute__((warn_unused_result)) bool fault_control_wanted_holds(const unsigned char *payload, core_str_t tail);
__attribute__((warn_unused_result)) bool fault_sweep_wanted_holds(const unsigned char *payload, core_str_t tail);

#endif
