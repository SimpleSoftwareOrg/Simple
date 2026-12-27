#ifndef APPS_FACTORY_LOOP_ISSUE_SRC_LOOPISSUE_PARTS_H
#define APPS_FACTORY_LOOP_ISSUE_SRC_LOOPISSUE_PARTS_H

#include "apps/factory/loop/issue/loopissue.h"

bool loopissue_wanted_judge(core_str_t body, const loopconf_words *judges);
bool loopissue_next_file(core_str_t *text, core_str_t *file);
bool loopissue_smaller(core_str_t left, core_str_t right);

#endif
