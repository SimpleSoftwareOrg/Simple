#ifndef TOOLS_STARTCOPY_BOXGATE_H
#define TOOLS_STARTCOPY_BOXGATE_H

#include <linux/filter.h>
#include <stdint.h>

enum { BOXGATE_FILTER_LEN = 10 };

extern const struct sock_filter boxgate_filter[BOXGATE_FILTER_LEN];

int32_t boxgate_run(int32_t count, char *words[]);

#endif
