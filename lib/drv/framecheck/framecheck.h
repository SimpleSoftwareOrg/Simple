#ifndef LIB_DRV_FRAMECHECK_FRAMECHECK_H
#define LIB_DRV_FRAMECHECK_FRAMECHECK_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/drv/loop/drvport.h"
#include "lib/fmt/pixcheck/pixcheck.h"
#include "lib/fmt/pngrows/pngrows.h"
#include "lib/mod/framecheck/catalog/framecheck_catalog.h"

enum { FRAMECHECK_PENDING_MAX = 16 };

typedef struct framecheck_kinds {
    uint16_t system;
    uint16_t wanted_kind;
    uint16_t done_kind;
    uint16_t reserved;
} framecheck_kinds;

typedef struct framecheck_blob_ops {
    evhost_blob_fn blob;
} framecheck_blob_ops;

typedef struct framecheck_config {
    evhost *host;
    const framecheck_blob_ops *blob;
    void *blob_context;
    framecheck_kinds kinds;
} framecheck_config;

typedef struct framecheck_pending {
    uint16_t kind;
    uint16_t len;
    uint32_t reserved;
    _Alignas(8) unsigned char payload[FRAMECHECK_DONE_BYTES];
} framecheck_pending;

typedef struct framecheck {
    framecheck_config config;
    drv_inlet inlet;
    _Alignas(8) unsigned char held[FRAMECHECK_DONE_BYTES];
    framecheck_pending pending[FRAMECHECK_PENDING_MAX];
    uint32_t pending_first;
    uint32_t pending_count;
    uint64_t dropped_answers;
    bool ready;
    uint8_t reserved[7];
    pngrows_work_t work;
    pixcheck_run check;
} framecheck;

__attribute__((warn_unused_result)) bool framecheck_init(framecheck *driver, const framecheck_config *config);
__attribute__((warn_unused_result)) drv framecheck_driver(framecheck *driver);
__attribute__((warn_unused_result)) uint64_t framecheck_dropped_answers(const framecheck *driver);

#endif
