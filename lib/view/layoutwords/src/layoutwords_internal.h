#ifndef LIB_VIEW_LAYOUTWORDS_SRC_LAYOUTWORDS_INTERNAL_H
#define LIB_VIEW_LAYOUTWORDS_SRC_LAYOUTWORDS_INTERNAL_H

#include <stdint.h>

#include "lib/view/layoutwords/layoutwords.h"

__attribute__((warn_unused_result)) layoutwords_rc layoutwords_right(const layoutwords_screen *screen);
__attribute__((warn_unused_result)) uint32_t layoutwords_area(const layout *tree, uint32_t node);
__attribute__((warn_unused_result)) uint32_t layoutwords_find(const layout *tree, const char *name);
void layoutwords_find_moved(const layoutwords_wish *wish, const layoutwords_room *room, layoutwords_result *result);
void layoutwords_put(core_buf_t *text, const char *words);
__attribute__((warn_unused_result)) const char *layoutwords_title(const layoutwords_screen *screen, const char *name);
void layoutwords_put_place(core_buf_t *text, const layouthistory *history);
void layoutwords_put_lists(core_buf_t *text, const layoutwords_screen *screen, const layout *tree);
void layoutwords_put_refusal(core_buf_t *text, layoutwords_rc refusal);

#endif
