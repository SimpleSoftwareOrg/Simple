#ifndef LIB_MOD_LANDING_CATALOG_SRC_LANDING_RULES_H
#define LIB_MOD_LANDING_CATALOG_SRC_LANDING_RULES_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/mod/landing/catalog/landing_catalog.h"
#include "lib/rt/evcontract/evcontract.h"

__attribute__((warn_unused_result)) bool landing_rules_hold(const ev_entry *entry, const unsigned char *event);
__attribute__((warn_unused_result)) bool landing_together(uint64_t one, uint64_t other);
__attribute__((warn_unused_result)) bool landing_digest_set(const uint8_t digest[LANDING_DIGEST_BYTES]);
__attribute__((warn_unused_result)) bool landing_id_fits(const uint8_t name[LANDING_DIGEST_BYTES], uint32_t id_bytes);
__attribute__((warn_unused_result)) bool landing_stored(const uint8_t digest[LANDING_DIGEST_BYTES], uint32_t bytes);
__attribute__((warn_unused_result)) ev_bytes landing_behind(ev_bytes payload, uint32_t fixed);
__attribute__((warn_unused_result)) bool landing_key_fits(const landing_key *key);
__attribute__((warn_unused_result)) bool landing_list_fits(ev_bytes text, uint32_t start, uint32_t bytes, uint32_t *count);

#endif
