#ifndef APPS_FACTORY_SAID_SAID_WORK_H
#define APPS_FACTORY_SAID_SAID_WORK_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "apps/factory/scan/scan.h"
#include "lib/base/core/buf.h"
#include "lib/fmt/said/said.h"

enum { SAID_LINE_MAX = 1048576, SAID_ARENA_BYTES = 8388608 };

typedef struct said_kept {
    said_command facts;
    char text[SAID_COMMAND_MAX];
} said_kept;

typedef struct said_work {
    const scan_key *key;
    said_facts facts;
    uint32_t used;
    bool skipping;
    bool ended;
    said_kept kept[SAID_COMMANDS_MAX];
    char message[SAID_MESSAGE_MAX];
    char line[SAID_LINE_MAX];
    _Alignas(max_align_t) unsigned char arena[SAID_ARENA_BYTES];
} said_work;

void said_begin(said_work *work, const scan_key *key, const said_list_head *head);
void said_feed(said_work *work, const char *bytes, size_t len);
bool said_finish(said_work *work, core_buf_t *into);

#endif
