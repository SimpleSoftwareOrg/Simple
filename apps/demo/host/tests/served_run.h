#ifndef APPS_DEMO_HOST_TESTS_SERVED_RUN_H
#define APPS_DEMO_HOST_TESTS_SERVED_RUN_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/drv/root/root.h"
#include "lib/drv/rootapp/rootapp.h"

enum { SERVED_RUN_BYTES = 4194304, SERVED_RUN_WIRES = 65536 };

typedef struct served_run {
    unsigned char events[SERVED_RUN_BYTES];
    size_t event_bytes;
    unsigned char wires[SERVED_RUN_WIRES];
    size_t wire_bytes;
    char hello[1024];
    bool counted;
} served_run;

__attribute__((warn_unused_result)) const root_config *served_run_linked(void);
__attribute__((warn_unused_result)) const char *served_run_take(served_run *run, const root_config *config);
__attribute__((warn_unused_result)) const char *served_run_seat(rootapp *into, const rootapp_export *exported, const evseat_room *room);

#endif
