#ifndef TOOLS_NODELAB_LABWORK_H
#define TOOLS_NODELAB_LABWORK_H

#include "lib/base/core/str.h"

enum { LABWORK_REFUSED = 2, LABWORK_BROKEN = 3, LABWORK_MIB_MOST = 1536 };

bool labwork_key(int32_t keeper, core_str_t *key);
int32_t labwork_run(int32_t count, char **words, core_str_t key, uint64_t node);
int32_t labwork_main(int32_t count, char **words);

#endif
