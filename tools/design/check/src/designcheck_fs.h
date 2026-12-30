#ifndef TOOLS_DESIGN_CHECK_SRC_DESIGNCHECK_FS_H
#define TOOLS_DESIGN_CHECK_SRC_DESIGNCHECK_FS_H

#include <dirent.h>

#include "tools/design/check/designcheck.h"

typedef struct dirent *(*designcheck_next_entry)(DIR *dir);

int designcheck_run_listing(const char *folder, const designcheck_options *options, designcheck_state *state, designcheck_next_entry next);

#endif
