#ifndef APPS_DESK_ROOT_DESK_ROOT_TRANSPORT_H
#define APPS_DESK_ROOT_DESK_ROOT_TRANSPORT_H

#include <stdint.h>

#include "lib/drv/https/https.h"
#include "lib/io/httpsx/httpsx.h"

typedef struct desk_root_https {
    httpsx_t client;
    _Alignas(16) unsigned char heap[HTTPSX_HEAP_BYTES];
    char outgoing[HTTPSX_OUT_BYTES];
    char incoming[HTTPSX_IN_BYTES];
} desk_root_https;

__attribute__((warn_unused_result)) https_outcome desk_root_https_exchange(void *context, const https_exchange *call, https_reply *reply);

#endif
