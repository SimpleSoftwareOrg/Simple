#ifndef SYSTEMS_FRONT_NOTIFY_CATALOG_TESTS_FULL_LIST_MODEL_H
#define SYSTEMS_FRONT_NOTIFY_CATALOG_TESTS_FULL_LIST_MODEL_H

#include <stdint.h>

__attribute__((warn_unused_result)) uint8_t full_list_reason(uint8_t pick);
__attribute__((warn_unused_result)) uint32_t full_list_until(uint8_t pick, int64_t time_us);
void full_list_rejected(uint32_t *until_s, uint8_t reason, int64_t time_us);
__attribute__((warn_unused_result)) uint32_t full_list_left(uint32_t until_s, int64_t time_us);

#endif
