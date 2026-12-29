#ifndef LIB_DRV_MEDIA_TESTS_MEDIAKIT_H
#define LIB_DRV_MEDIA_TESTS_MEDIAKIT_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/drv/media/media.h"
#include "lib/sim/simfs/simfs.h"

enum {
    MEDIAKIT_NBF = 1765000000,
    MEDIAKIT_EXP = MEDIAKIT_NBF + 3600,
    MEDIAKIT_NOW = MEDIAKIT_NBF + 200,
    MEDIAKIT_HEAD_ROOM = 16384,
    MEDIAKIT_FILES = 512,
    MEDIAKIT_DATA_BYTES = 8388608,
    MEDIAKIT_SMALL_PART = 16,
    MEDIAKIT_CAP_BYTES = 1073741824
};

typedef struct mediakit_head {
    const char *method;
    const char *target;
    const char *origin;
    const char *fetch_site;
    const char *token;
    const char *type;
    const char *length;
    const char *extra;
} mediakit_head;

typedef struct mediakit_census {
    uint32_t finals;
    uint32_t stagings;
    uint32_t others;
    uint32_t unsound;
    uint64_t final_bytes;
} mediakit_census;

extern const char mediakit_origin[];
extern const char mediakit_email[];
extern const char mediakit_email_token[];
extern const char mediakit_service_token[];
extern media_store mediakit_store;
extern simfs_t mediakit_fs;
extern media_window mediakit_window;
extern unsigned char mediakit_body[MEDIA_PART_BYTES_MAX + 1];
extern media_stored mediakit_stored;

__attribute__((warn_unused_result)) const unsigned char *mediakit_bytes(const char *text);
__attribute__((warn_unused_result)) signin_store *mediakit_keys(void);
__attribute__((warn_unused_result)) const media_site *mediakit_site(void);

__attribute__((warn_unused_result)) mediakit_head mediakit_get(const char *target);
__attribute__((warn_unused_result)) mediakit_head mediakit_post(const char *target, const char *length);
__attribute__((warn_unused_result)) mediakit_head mediakit_put(const char *target, const char *length);
__attribute__((warn_unused_result)) size_t mediakit_build(const mediakit_head *spec, unsigned char *out, size_t capacity);
__attribute__((warn_unused_result)) media_head_rc mediakit_check_bytes(const unsigned char *bytes, size_t len, int64_t now_utc, media_request *request);
__attribute__((warn_unused_result)) media_head_rc mediakit_check(const mediakit_head *spec, media_request *request);
__attribute__((warn_unused_result)) uint16_t mediakit_status(const mediakit_head *spec);

__attribute__((warn_unused_result)) bool mediakit_start(size_t part_bytes, uint64_t reserve_bytes);
__attribute__((warn_unused_result)) ports_kfs_t mediakit_files(void);
void mediakit_fill(unsigned char *bytes, size_t len, uint32_t seed);
void mediakit_let(uint32_t upload);
__attribute__((warn_unused_result)) media_outcome mediakit_write(uint32_t upload, uint32_t part, size_t len, uint32_t seed);
__attribute__((warn_unused_result)) bool mediakit_exists(core_str_t name);
__attribute__((warn_unused_result)) core_str_t mediakit_staging_name(uint32_t upload, uint32_t part);
__attribute__((warn_unused_result)) bool mediakit_staging_exists(uint32_t upload, uint32_t part);
__attribute__((warn_unused_result)) bool mediakit_holds(core_str_t name, const unsigned char *bytes, size_t len);
__attribute__((warn_unused_result)) bool mediakit_final_holds(const unsigned char *hash, const unsigned char *bytes, size_t len);
__attribute__((warn_unused_result)) mediakit_census mediakit_count(void);
__attribute__((warn_unused_result)) bool mediakit_put_file(core_str_t name, const unsigned char *bytes, size_t len);
__attribute__((warn_unused_result)) core_str_t mediakit_hash_name(const unsigned char *hash);
void mediakit_digest(const unsigned char *bytes, size_t len, unsigned char *hash);
__attribute__((warn_unused_result)) bool mediakit_fault(simfs_fault_kind_t kind, uint64_t arg);

#endif
