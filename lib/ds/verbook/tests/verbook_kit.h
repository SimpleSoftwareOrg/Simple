#ifndef LIB_DS_VERBOOK_TESTS_VERBOOK_KIT_H
#define LIB_DS_VERBOOK_TESTS_VERBOOK_KIT_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/ds/verbook/verbook.h"

enum { VERBOOK_KIT_SENDER = 5, VERBOOK_KIT_PERSON = 7, VERBOOK_KIT_NOW = 1797336000 };

extern const verbook_setup verbook_kit_setup;

verbook *verbook_kit_begin(void);
verbook *verbook_kit_run(uint32_t versions);
uint64_t verbook_kit_now(void);

verbook_digest verbook_kit_digest(uint32_t version);
verbook_order verbook_kit_order(uint32_t version, uint64_t number);
verbook_rc verbook_kit_take(uint32_t version, uint64_t number);
verbook_rc verbook_kit_start(void);
verbook_rc verbook_kit_back(uint32_t version);
verbook_rc verbook_kit_bar(uint32_t version);

uint32_t verbook_kit_version(verbook_state state);
bool verbook_kit_may_delete(uint32_t version);
void verbook_kit_remember(void);
bool verbook_kit_unchanged(void);

#endif
