#ifndef LIB_VIEW_KEYTABLE_TESTS_KEYTABLE_KIT_H
#define LIB_VIEW_KEYTABLE_TESTS_KEYTABLE_KIT_H

#include <stdbool.h>

#include "lib/view/keytable/keytable.h"

typedef enum { FIND = 0, FRESH, NEXT, OPEN_IT, APPROVE, SEND_BACK, DISCARD, STOP, KEYTABLE_KIT_ACTIONS } keytable_kit_name;

extern const keytable_action keytable_kit_actions[KEYTABLE_KIT_ACTIONS];

const keytable *keytable_kit_start(keytable *table);
keytable_rc keytable_kit_change(keytable *table, const char *line, uint32_t *which);
keytable_key keytable_kit_key(const char *text);
const char *keytable_kit_write(keytable_key key);
const char *keytable_kit_text(const keytable *table, const char *panel, uint32_t action);
bool keytable_kit_is_standard(const keytable *table);

#endif
