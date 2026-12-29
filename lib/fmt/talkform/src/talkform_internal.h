#ifndef LIB_FMT_TALKFORM_SRC_TALKFORM_INTERNAL_H
#define LIB_FMT_TALKFORM_SRC_TALKFORM_INTERNAL_H

#include <stddef.h>

#include "lib/fmt/talkform/talkform.h"

enum { TALKFORM_SLOTS = 5 };

typedef struct talkform_slot {
    talkform_field field;
    uint32_t least;
    uint32_t most;
} talkform_slot;

extern const char *const talkform_words[TALKFORM_FIELDS];
extern const char *const talkform_kind_words[TALKFORM_KINDS];
extern const talkform_slot talkform_slots[TALKFORM_KINDS][TALKFORM_SLOTS];

__attribute__((warn_unused_result)) bool talkform_same(core_str_t text, const char *word);
__attribute__((warn_unused_result)) bool talkform_is_receiver(core_str_t name);
__attribute__((warn_unused_result)) size_t talkform_bad_byte(core_str_t text);
__attribute__((warn_unused_result)) talkform_reason talkform_keep(talkform *form, talkform_field field, core_str_t value);

#endif
