#ifndef LIB_DRV_NODELINK_NODELINK_H
#define LIB_DRV_NODELINK_NODELINK_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/base/ports/ports.h"
#include "lib/drv/loop/drvport.h"
#include "lib/drv/nodeframe/nodeframe.h"
#include "lib/drv/nodehealth/nodehealth.h"
#include "lib/rt/evhost/evhost.h"

enum { NODELINK_BEAT_MS = 2000, NODELINK_FRAMES_MOST = 1024 };

typedef struct nodelink_frame {
    _Alignas(8) unsigned char bytes[NODEFRAME_MOST_BYTES];
    uint32_t len;
} nodelink_frame;

typedef struct nodelink_wire_ops {
    bool (*send)(void *context, uint16_t node, const unsigned char *frame, uint32_t len);
    bool (*take)(void *context, nodelink_frame *frame);
    void (*wait)(void *context, uint32_t milliseconds);
} nodelink_wire_ops;

typedef struct nodelink_wire {
    void *context;
    const nodelink_wire_ops *ops;
} nodelink_wire;

typedef struct nodelink_kinds {
    uint16_t system;
    uint16_t report;
    uint16_t refused;
    uint16_t node_changed;
    uint16_t want;
} nodelink_kinds;

typedef struct nodelink_config {
    evhost *host;
    ports_clock_t clock;
    nodelink_wire wire;
    nodelink_kinds kinds;
    uint32_t watched;
} nodelink_config;

typedef struct nodelink_heard {
    uint64_t own_ms;
    uint64_t starts;
} nodelink_heard;

typedef struct nodelink {
    nodelink_config config;
    nodehealth health;
    nodelink_heard heard[NODEHEALTH_NODES];
    drv_inlet inlet;
    uint64_t beat_at_ms;
    bool begun;
    nodelink_frame frame;
    _Alignas(8) unsigned char held[NODEFRAME_MOST_BYTES];
    unsigned char out[NODEFRAME_MOST_BYTES];
} nodelink;

__attribute__((warn_unused_result)) bool nodelink_init(nodelink *link, const nodelink_config *config);
__attribute__((warn_unused_result)) drv nodelink_driver(nodelink *link);

#endif
