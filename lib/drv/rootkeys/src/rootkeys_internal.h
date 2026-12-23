#ifndef LIB_DRV_ROOTKEYS_SRC_ROOTKEYS_INTERNAL_H
#define LIB_DRV_ROOTKEYS_SRC_ROOTKEYS_INTERNAL_H

#include "lib/drv/rootkeys/rootkeys.h"

void root_keys_say_off(const root_crew *crew, const char *cause);
void root_keys_shut(const root_crew *crew, const root_key_page *page);
void root_keys_say_shut(const root_crew *crew, const char *cause);

#endif
