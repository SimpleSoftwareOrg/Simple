#ifndef LIB_DRV_MEDIA_SRC_MEDIA_INTERNAL_H
#define LIB_DRV_MEDIA_SRC_MEDIA_INTERNAL_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/drv/media/media.h"
#include "lib/drv/webhead/webhead.h"

enum { MEDIA_FINAL_NAME_BYTES = 64, MEDIA_STAGING_NAME_BYTES = 16, MEDIA_STAGING_PREFIX_BYTES = 5 };

typedef webhead_bytes media_bytes;

typedef struct media_name {
    char text[MEDIA_FINAL_NAME_BYTES + 1];
} media_name;

typedef enum media_page { MEDIA_PAGE_MORE = 0, MEDIA_PAGE_DONE, MEDIA_PAGE_FAILED } media_page;

typedef struct media_visitor {
    void *context;
    media_page (*visit)(void *context, const ports_kfs_dirent_t *entry);
} media_visitor;

__attribute__((warn_unused_result)) bool media_hash(const unsigned char *bytes, size_t len, unsigned char *hash);
__attribute__((warn_unused_result)) core_str_t media_final_name(media_name *name, const unsigned char *hash);
__attribute__((warn_unused_result)) core_str_t media_staging_name(media_name *name, uint32_t upload, uint32_t part);
__attribute__((warn_unused_result)) bool media_staging_upload(const char *text, size_t len, uint32_t *upload);
__attribute__((warn_unused_result)) bool media_final_hash(const char *text, size_t len, unsigned char *hash);
__attribute__((warn_unused_result)) bool media_is_staging(const char *text, size_t len);

typedef enum media_probe { MEDIA_PROBE_MISSING = 0, MEDIA_PROBE_FOUND = 1, MEDIA_PROBE_FAILED = 2 } media_probe;

typedef struct media_piece {
    const unsigned char *bytes;
    size_t len;
    bool added;
} media_piece;

__attribute__((warn_unused_result)) media_outcome media_walk(media_store *store, core_str_t from, const media_visitor *visitor);
__attribute__((warn_unused_result)) media_outcome media_fail(media_store *store);
__attribute__((warn_unused_result)) media_outcome media_count(media_store *store);
__attribute__((warn_unused_result)) bool media_promised(const media_store *store, media_part_id target, size_t len);
__attribute__((warn_unused_result)) media_probe media_size(const media_store *store, core_str_t name, uint64_t *size);
__attribute__((warn_unused_result)) media_outcome media_room(media_store *store, size_t len);
__attribute__((warn_unused_result)) media_outcome media_replace(media_store *store, core_str_t name, const unsigned char *bytes, size_t len);
__attribute__((warn_unused_result)) media_outcome media_keep(media_store *store, media_piece *piece, const unsigned char *hash);
__attribute__((warn_unused_result)) media_outcome media_written(ports_kfs_err_t written);

typedef struct media_check {
    const media_site *site;
    const media_head *head;
    media_work *work;
    media_request *request;
    webhead_fields fields;
} media_check;

__attribute__((warn_unused_result)) uint16_t media_person_status(media_check *check, bool reading);

#endif
