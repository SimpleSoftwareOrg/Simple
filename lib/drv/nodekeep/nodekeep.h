#ifndef LIB_DRV_NODEKEEP_NODEKEEP_H
#define LIB_DRV_NODEKEEP_NODEKEEP_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/base/ports/ports.h"
#include "lib/drv/nodeframe/nodeframe.h"
#include "lib/fmt/attemptfile/attemptfile.h"
#include "lib/mod/nodework/catalog/nodework_catalog.h"

enum { NODEKEEP_TRIES = NODEWORK_TRIES_MOST, NODEKEEP_BOXES = 64, NODEKEEP_LISTING = 16, NODEKEEP_REPORT_BYTES = 3136 };

enum { NODEKEEP_BEAT_MS = 2000, NODEKEEP_REPORT_MS = 60000 };

typedef enum nodekeep_box { NODEKEEP_BOX_GONE = 0, NODEKEEP_BOX_STARTING, NODEKEEP_BOX_ALIVE } nodekeep_box;

typedef struct nodekeep_boxes_ops {
    bool (*start)(void *context, const attemptfile_spec *spec);
    void (*stop)(void *context, const attemptfile_key *key);
    nodekeep_box (*state)(void *context, const attemptfile_key *key);
    uint32_t (*list)(void *context, attemptfile_key *keys, uint32_t capacity);
    bool (*forget)(void *context, const attemptfile_key *key);
} nodekeep_boxes_ops;

typedef struct nodekeep_boxes {
    void *context;
    const nodekeep_boxes_ops *ops;
} nodekeep_boxes;

typedef struct nodekeep_line {
    void *context;
    bool (*send)(void *context, const unsigned char *frame, uint32_t len);
} nodekeep_line;

typedef struct nodekeep_setup {
    ports_kfs_t files;
    nodekeep_boxes boxes;
    nodekeep_line line;
    nodework_demand size;
    uint64_t boot;
    uint32_t cluster;
    uint32_t epoch;
    uint16_t node;
} nodekeep_setup;

typedef struct nodekeep_try {
    nodework_seen seen;
    nodework_demand demand;
    nodekeep_box box;
    bool stopping;
} nodekeep_try;

typedef struct nodekeep {
    nodekeep_setup setup;
    nodekeep_try tries[NODEKEEP_TRIES + 1];
    attemptfile_closed closed;
    uint64_t starts;
    uint64_t reports;
    uint64_t unsent;
    uint64_t report_at_ms;
    uint64_t beat_at_ms;
    uint64_t heard_ms;
    uint64_t heard_starts;
    bool changed;
    bool failed;
    uint8_t bytes[ATTEMPTFILE_CLOSED_BYTES];
    ports_kfs_dirent_t listing[NODEKEEP_LISTING];
    attemptfile_key keys[NODEKEEP_BOXES];
    unsigned char report[NODEKEEP_REPORT_BYTES];
    unsigned char frame[NODEFRAME_MOST_BYTES];
} nodekeep;

__attribute__((warn_unused_result)) bool nodekeep_open(nodekeep *node, const nodekeep_setup *setup);
__attribute__((warn_unused_result)) bool nodekeep_take(nodekeep *node, const unsigned char *frame, uint32_t len);
__attribute__((warn_unused_result)) bool nodekeep_turn(nodekeep *node, uint64_t now_ms);

#endif
