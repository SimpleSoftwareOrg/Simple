#ifndef APPS_FACTORY_LOOP_CLEAN_SRC_LOOPTREE_OPEN_H
#define APPS_FACTORY_LOOP_CLEAN_SRC_LOOPTREE_OPEN_H

#include <stdint.h>

__attribute__((warn_unused_result)) int32_t looptree_open_top(const char *path);
__attribute__((warn_unused_result)) int32_t looptree_open_below(int32_t above, const char *name);
__attribute__((warn_unused_result)) int32_t looptree_open_whole(int32_t above, const char *name);

#endif
