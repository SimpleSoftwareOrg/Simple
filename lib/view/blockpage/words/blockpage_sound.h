#ifndef LIB_VIEW_BLOCKPAGE_WORDS_BLOCKPAGE_SOUND_H
#define LIB_VIEW_BLOCKPAGE_WORDS_BLOCKPAGE_SOUND_H

#include <stdbool.h>
#include <stddef.h>

#include "lib/base/core/str.h"

enum { BLOCKPAGE_KEY = 8, BLOCKPAGE_ADDRESS_BYTES = 200 };

__attribute__((warn_unused_result)) bool blockpage_key_sound(core_str_t key);
__attribute__((warn_unused_result)) bool blockpage_address_sound(core_str_t address);
__attribute__((warn_unused_result)) bool blockpage_icon_known(core_str_t icon);

#endif
