#ifndef LIB_DS_VERBOOK_TESTS_VERBOOK_KIT_H
#define LIB_DS_VERBOOK_TESTS_VERBOOK_KIT_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/ds/verbook/verbook.h"

enum { VERBOOK_KIT_SENDER = 5, VERBOOK_KIT_PERSON = 7, VERBOOK_KIT_NOW = 1797336000 };

extern const verbook_setup verbook_kit_setup;

__attribute__((warn_unused_result)) verbook *verbook_kit_begin(void);
__attribute__((warn_unused_result)) verbook *verbook_kit_run(uint32_t versions);
__attribute__((warn_unused_result)) uint64_t verbook_kit_now(void);

__attribute__((warn_unused_result)) verbook_digest verbook_kit_digest(uint32_t version);
__attribute__((warn_unused_result)) verbook_order verbook_kit_order(uint32_t version, uint64_t number);
__attribute__((warn_unused_result)) verbook_rc verbook_kit_take(uint32_t version, uint64_t number);
__attribute__((warn_unused_result)) verbook_rc verbook_kit_start(void);
__attribute__((warn_unused_result)) verbook_rc verbook_kit_back(uint32_t version);
__attribute__((warn_unused_result)) verbook_rc verbook_kit_bar(uint32_t version);

__attribute__((warn_unused_result)) uint32_t verbook_kit_version(verbook_state state);
__attribute__((warn_unused_result)) bool verbook_kit_may_delete(uint32_t version);
void verbook_kit_remember(void);
__attribute__((warn_unused_result)) bool verbook_kit_unchanged(void);

#endif
