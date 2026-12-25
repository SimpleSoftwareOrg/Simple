#ifndef LIB_DRV_USEKEY_SRC_USEKEY_INTERNAL_H
#define LIB_DRV_USEKEY_SRC_USEKEY_INTERNAL_H

#include "lib/drv/usekey/usekey.h"

void usekey_wipe(void *memory, size_t bytes);
void usekey_tell_why(usekey *key, usekey_why why);
void usekey_drop(usekey *key, uint32_t place);
void usekey_cut(usekey *key, usekey_why why);
void usekey_set_day(usekey *key, int64_t utc_s);
void usekey_talk(usekey *key);

#endif
