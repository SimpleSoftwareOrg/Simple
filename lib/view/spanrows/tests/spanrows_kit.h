#ifndef LIB_VIEW_SPANROWS_TESTS_SPANROWS_KIT_H
#define LIB_VIEW_SPANROWS_TESTS_SPANROWS_KIT_H

#include "lib/view/spanrows/spanrows.h"

enum { SPANROWS_KIT_TEXT = 1024, SPANROWS_KIT_FILL = 0xA5 };

extern spanrows_room spanrows_kit_room;
extern spanrows spanrows_kit_rows;

void spanrows_kit_clear(void);
__attribute__((warn_unused_result)) spanrows_span *spanrows_kit_add(uint64_t key, uint64_t cause, uint64_t start_us, uint64_t end_us);
__attribute__((warn_unused_result)) spanrows_answer spanrows_kit_look(uint64_t now_us);
__attribute__((warn_unused_result)) const char *spanrows_kit_row(uint32_t index);
__attribute__((warn_unused_result)) const char *spanrows_kit_lines(uint32_t first, uint32_t count);

#endif
