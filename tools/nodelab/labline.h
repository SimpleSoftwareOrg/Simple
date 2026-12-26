#ifndef TOOLS_NODELAB_LABLINE_H
#define TOOLS_NODELAB_LABLINE_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/base/core/str.h"

typedef enum labkind { LAB_START = 0, LAB_FINISH, LAB_TWICE, LAB_KILLED, LAB_MORTAL, LAB_WANTED, LAB_PLACED, LAB_ENDED, LAB_NOT_STARTED,
                       LAB_DROPPED, LAB_HEALTH, LAB_KINDS } labkind;

typedef enum labpart { LAB_RECORD = 0, LAB_JOB, LAB_NODE, LAB_PID, LAB_AT, LAB_CODE, LAB_FROM, LAB_TO, LAB_CLASS, LAB_CAUSE, LAB_MARK, LAB_STATE,
                       LAB_PARTS } labpart;

enum { LAB_PURE = 0, LAB_EXCLUSIVE };
enum { LAB_EXIT = 0, LAB_WALL, LAB_MEMORY, LAB_DISK, LAB_STOPPED, LAB_REBOOT, LAB_LOST };
enum { LAB_COUNTS = 0, LAB_EXTRA };

typedef struct labline {
    labkind kind;
    core_str_t key;
    uint64_t placed;
    core_str_t digest;
    uint64_t part[LAB_PARTS];
} labline;

bool labline_key(core_str_t text, uint64_t *placed);
bool labline_next(core_str_t *rest, labkind first, labkind last, labline *line);

#endif
