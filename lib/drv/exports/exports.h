#ifndef LIB_DRV_EXPORTS_EXPORTS_H
#define LIB_DRV_EXPORTS_EXPORTS_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/drv/loop/drvport.h"
#include "lib/drv/media/media.h"
#include "lib/mod/export/catalog/export_catalog.h"

enum { EXPORTS_ANSWERS = 8, EXPORTS_OWED = 64 };

typedef struct exports_ask {
    uint32_t case_id;
    uint32_t editor;
} exports_ask;

typedef struct exports_text {
    unsigned char *bytes;
    uint32_t capacity;
    uint32_t len;
} exports_text;

typedef struct exports_source_ops {
    uint8_t (*make)(const void *context, const exports_ask *ask, exports_text *text);
} exports_source_ops;

typedef struct exports_source {
    const void *context;
    const exports_source_ops *ops;
} exports_source;

typedef struct exports_kinds {
    uint16_t system;
    uint16_t write_kind;
    uint16_t written_kind;
    uint16_t drop_kind;
} exports_kinds;

typedef struct exports_file {
    uint8_t hash[EXPORT_HASH_BYTES];
} exports_file;

typedef struct exports_config {
    evhost *host;
    media_store *store;
    ports_clock_t mono;
    exports_source source;
    exports_kinds kinds;
} exports_config;

typedef struct exports {
    exports_config config;
    export_written pending[EXPORTS_ANSWERS];
    drv_inlet inlet;
    _Alignas(8) unsigned char held[EXPORT_WRITTEN_BYTES];
    uint32_t pending_first;
    uint32_t pending_count;
    exports_file owed[EXPORTS_OWED];
    uint64_t owed_at_ms;
    uint32_t owed_count;
    bool beyond;
    bool sweep_owed;
    bool ready;
    bool usable;
    bool low_space;
    media_stored stored;
    _Alignas(16) unsigned char text[EXPORT_BYTES_LIMIT];
} exports;

__attribute__((warn_unused_result)) bool exports_init(exports *driver, const exports_config *config);
__attribute__((warn_unused_result)) drv exports_driver(exports *driver);
__attribute__((warn_unused_result)) uint32_t exports_owed(const exports *driver);

#endif
