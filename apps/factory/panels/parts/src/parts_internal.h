#ifndef APPS_FACTORY_PANELS_PARTS_SRC_PARTS_INTERNAL_H
#define APPS_FACTORY_PANELS_PARTS_SRC_PARTS_INTERNAL_H

#include "apps/factory/panels/parts/parts.h"

enum { PARTS_NAME_ROOM = PANELS_PART_NAME_MAX + 1 };

void parts_note_fault(panels_pen *pen);
__attribute__((warn_unused_result)) bool parts_fail(panels_pen *pen);
__attribute__((warn_unused_result)) const char *parts_name(panels_pen *pen, const char *part, const char *end, char room[PARTS_NAME_ROOM]);
void parts_words(panels_pen *pen, const char *part, core_str_t words, const char *look);
void parts_path(panels_pen *pen, const char *key, const char *path);
void parts_action(panels_pen *pen, const parts_press *press, bool with_key);

#endif
