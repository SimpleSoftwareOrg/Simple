#ifndef LIB_DRV_ROOTAPP_ROOTAPP_H
#define LIB_DRV_ROOTAPP_ROOTAPP_H

#include <stdbool.h>

#include "lib/drv/root/root.h"
#include "lib/drv/rootapp/rootapp_export.h"
#include "lib/rt/evhost/seat/evseat.h"

enum { ROOTAPP_SENTENCE_BYTES = 192 };

typedef enum { ROOTAPP_REFUSED = 0, ROOTAPP_GOING, ROOTAPP_READY } rootapp_state;

typedef struct rootapp_host {
    const evseat_room *room;
    bool local_allowed;
} rootapp_host;

typedef struct rootapp {
    evseat seat;
    evseat_report report;
    root_config config;
    const root_config *foreign;
    char sentence[ROOTAPP_SENTENCE_BYTES];
} rootapp;

__attribute__((warn_unused_result)) rootapp_state rootapp_begin(rootapp *application, const rootapp_export *exported, const rootapp_host *host);
__attribute__((warn_unused_result)) rootapp_state rootapp_turn(rootapp *application);

#endif
