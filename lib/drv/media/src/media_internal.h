#ifndef LIB_DRV_MEDIA_SRC_MEDIA_INTERNAL_H
#define LIB_DRV_MEDIA_SRC_MEDIA_INTERNAL_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/drv/media/media.h"
#include "mbedtls/sha256.h"

enum { MEDIA_FINAL_NAME_BYTES = 64, MEDIA_STAGING_NAME_BYTES = 16, MEDIA_STAGING_PREFIX_BYTES = 5 };

typedef enum media_field_index {
    MEDIA_FIELD_LENGTH = 0,
    MEDIA_FIELD_TYPE,
    MEDIA_FIELD_ORIGIN,
    MEDIA_FIELD_FETCH_SITE,
    MEDIA_FIELD_TOKEN,
    MEDIA_FIELD_TRANSFER,
    MEDIA_FIELD_EXPECT,
    MEDIA_FIELD_RANGE,
    MEDIA_FIELD_IF_RANGE,
    MEDIA_FIELD_COUNT
} media_field_index;

typedef struct media_bytes {
    const unsigned char *bytes;
    size_t len;
} media_bytes;

typedef struct media_field {
    media_bytes value;
    uint32_t count;
} media_field;

typedef struct media_fields {
    media_field field[MEDIA_FIELD_COUNT];
    media_bytes method;
    media_bytes target;
} media_fields;

typedef struct media_name {
    char text[MEDIA_FINAL_NAME_BYTES + 1];
} media_name;

typedef enum media_page { MEDIA_PAGE_MORE = 0, MEDIA_PAGE_DONE, MEDIA_PAGE_FAILED } media_page;

typedef struct media_visitor {
    void *context;
    media_page (*visit)(void *context, const ports_kfs_dirent_t *entry);
} media_visitor;

typedef struct media_finish {
    media_store *store;
    media_stored *stored;
    uint32_t upload;
    uint32_t count;
    uint64_t total;
    mbedtls_sha256_context whole;
} media_finish;

uint16_t media_head_scan(const unsigned char *bytes, size_t end, media_fields *fields);
bool media_bytes_equal(media_bytes bytes, core_str_t text);
bool media_bytes_equal_folded(media_bytes bytes, core_str_t text);

bool media_hash(const unsigned char *bytes, size_t len, unsigned char *hash);
core_str_t media_final_name(media_name *name, const unsigned char *hash);
core_str_t media_staging_name(media_name *name, uint32_t upload, uint32_t part);
bool media_staging_upload(const char *text, size_t len, uint32_t *upload);
bool media_final_hash(const char *text, size_t len, unsigned char *hash);
bool media_is_staging(const char *text, size_t len);

media_outcome media_walk(media_store *store, core_str_t from, const media_visitor *visitor);
media_outcome media_count(media_store *store);
bool media_promised(const media_store *store, media_part_id target, size_t len);
bool media_size(const media_store *store, core_str_t name, uint64_t *size);
media_outcome media_room(const media_store *store, size_t len);
media_outcome media_keep(media_store *store, const unsigned char *bytes, size_t len, const unsigned char *hash);
media_outcome media_written(ports_kfs_err_t written);

#endif
