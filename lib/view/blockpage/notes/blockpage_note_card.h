#ifndef LIB_VIEW_BLOCKPAGE_NOTES_BLOCKPAGE_NOTE_CARD_H
#define LIB_VIEW_BLOCKPAGE_NOTES_BLOCKPAGE_NOTE_CARD_H

#include <stdbool.h>
#include <stddef.h>

#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"

void blockpage_note_card_parts(core_buf_t *out, bool pressed);
__attribute__((warn_unused_result)) bool blockpage_note_deed_sound(core_str_t deed, size_t most);

#endif
