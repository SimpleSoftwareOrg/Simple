#ifndef LIB_VIEW_SCREENASKS_SRC_SCREENASKS_INTERNAL_H
#define LIB_VIEW_SCREENASKS_SRC_SCREENASKS_INTERNAL_H

#include "lib/view/screenasks/screenasks.h"

enum { SCREENASKS_NOWHERE = SCREENASKS_OPEN_MAX };

__attribute__((warn_unused_result)) uint32_t screenasks_place(const screenasks_book *book, const screenasks_number *number, uint64_t person);
__attribute__((warn_unused_result)) bool screenasks_usable(const screenasks_book *book, const screenasks_number *number);
__attribute__((warn_unused_result)) bool screenasks_alive(const screenasks_entry *entry, uint64_t now);
void screenasks_begin(screenasks_book *book, screenasks_entry *entry, const screenasks_number *number, uint64_t now);

#endif
