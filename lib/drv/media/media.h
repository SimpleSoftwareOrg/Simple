#ifndef LIB_DRV_MEDIA_MEDIA_H
#define LIB_DRV_MEDIA_MEDIA_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/base/ports/ports.h"
#include "lib/edge/tokencheck/tokencheck.h"
#include "lib/mod/signin/catalog/signin_catalog.h"

enum {
    MEDIA_PART_BYTES_MAX = 1048576,
    MEDIA_PARTS_MAX = 64,
    MEDIA_TOTAL_BYTES_MAX = 67108864,
    MEDIA_HEAD_BYTES_MAX = 8192,
    MEDIA_JSON_BYTES_MAX = 512,
    MEDIA_HASH_BYTES = 32,
    MEDIA_LISTING = 256,
    MEDIA_REAP_DROPS = 8,
    MEDIA_OPENS_MAX = 16,
    MEDIA_CHUNK_BYTES = 4096,
    MEDIA_HASH_STATE_BYTES = 128,
    MEDIA_FILE_MODE = 0600
};

enum {
    MEDIA_STATUS_OK = 200,
    MEDIA_STATUS_PART = 206,
    MEDIA_STATUS_BAD_REQUEST = 400,
    MEDIA_STATUS_UNAUTHORIZED = 401,
    MEDIA_STATUS_FORBIDDEN = 403,
    MEDIA_STATUS_NOT_FOUND = 404,
    MEDIA_STATUS_METHOD = 405,
    MEDIA_STATUS_CONFLICT = 409,
    MEDIA_STATUS_LENGTH_REQUIRED = 411,
    MEDIA_STATUS_TOO_LARGE = 413,
    MEDIA_STATUS_MEDIA_TYPE = 415,
    MEDIA_STATUS_PAST_END = 416,
    MEDIA_STATUS_TOO_MANY = 429,
    MEDIA_STATUS_HEAD_TOO_LARGE = 431,
    MEDIA_STATUS_INTERNAL = 500,
    MEDIA_STATUS_TRY_AGAIN = 503,
    MEDIA_STATUS_NO_ROOM = 507
};

_Static_assert(MEDIA_TOTAL_BYTES_MAX == MEDIA_PART_BYTES_MAX * MEDIA_PARTS_MAX, "the total cap is the part cap times the part count");

typedef enum media_route {
    MEDIA_ROUTE_NONE = 0,
    MEDIA_ROUTE_PAGE = 1,
    MEDIA_ROUTE_SCRIPT = 2,
    MEDIA_ROUTE_OPEN = 3,
    MEDIA_ROUTE_PART = 4,
    MEDIA_ROUTE_DONE = 5,
    MEDIA_ROUTE_ITEM = 6,
    MEDIA_ROUTE_EXPORT = 7,
    MEDIA_ROUTE_ORIGINAL = 8
} media_route;

typedef enum media_method { MEDIA_METHOD_OTHER = 0, MEDIA_METHOD_GET = 1, MEDIA_METHOD_POST = 2, MEDIA_METHOD_PUT = 3 } media_method;

typedef enum media_type {
    MEDIA_TYPE_UNKNOWN = 0,
    MEDIA_TYPE_JPEG = 1,
    MEDIA_TYPE_PNG = 2,
    MEDIA_TYPE_WEBP = 3,
    MEDIA_TYPE_MP4 = 4,
    MEDIA_TYPE_WEBM = 5,
    MEDIA_TYPE_MARKDOWN = 6,
    MEDIA_TYPE_QUICKTIME = 7
} media_type;

typedef enum media_head_rc { MEDIA_HEAD_NEED_MORE = 0, MEDIA_HEAD_ADMITTED = 1, MEDIA_HEAD_REFUSED = 2 } media_head_rc;

typedef enum media_outcome {
    MEDIA_OK = 0,
    MEDIA_REFUSED = 1,
    MEDIA_INCOMPLETE = 2,
    MEDIA_NO_ROOM = 3,
    MEDIA_DISK = 4,
    MEDIA_FULL = 5,
    MEDIA_BUSY = 6
} media_outcome;

typedef enum media_answer_kind {
    MEDIA_ANSWER_PAGE = 0,
    MEDIA_ANSWER_SCRIPT = 1,
    MEDIA_ANSWER_JSON = 2,
    MEDIA_ANSWER_MEDIA = 3,
    MEDIA_ANSWER_ERROR = 4
} media_answer_kind;

typedef enum media_range_form { MEDIA_RANGE_NONE = 0, MEDIA_RANGE_FROM = 1, MEDIA_RANGE_LAST = 2 } media_range_form;

typedef struct media_range {
    media_range_form form;
    uint64_t first;
    uint64_t last;
} media_range;

typedef enum media_reach { MEDIA_REACH_WHOLE = 0, MEDIA_REACH_PART = 1, MEDIA_REACH_PAST = 2 } media_reach;

typedef struct media_span {
    media_reach reach;
    uint64_t first;
    uint64_t bytes;
} media_span;

typedef struct media_path {
    media_route route;
    uint32_t number;
    uint32_t part;
} media_path;

typedef struct media_site {
    core_str_t origin;
    edgetoken_config_t token;
} media_site;

typedef struct media_head {
    unsigned char *bytes;
    size_t len;
    const signin_store *keys;
    int64_t now_utc;
} media_head;

typedef struct media_work {
    _Alignas(16) unsigned char scratch[EDGETOKEN_SCRATCH_BYTES];
    edgetoken_result_t result;
} media_work;

typedef struct media_request {
    media_path path;
    media_method method;
    media_method allow;
    uint16_t status;
    uint16_t email_len;
    size_t head_bytes;
    size_t body_bytes;
    media_range range;
    char email[EDGETOKEN_EMAIL_BYTES];
} media_request;

typedef struct media_window {
    _Alignas(16) unsigned char bytes[MEDIA_PART_BYTES_MAX];
} media_window;

typedef struct media_store_config {
    ports_kfs_t files;
    uint64_t reserve_bytes;
    uint64_t cap_bytes;
    size_t part_bytes;
} media_store_config;

typedef struct media_usage {
    uint64_t bytes;
    uint64_t files;
} media_usage;

typedef struct media_promise {
    uint64_t bytes;
    uint32_t upload;
    uint32_t reserved;
} media_promise;

typedef struct media_index {
    const void *context;
    bool (*known)(const void *context, const unsigned char *hash);
} media_index;

typedef struct media_reap {
    bool running;
    uint32_t missed;
    size_t from_len;
    char from[PORTS_KFS_NAME_MAX + 1];
} media_reap;

typedef struct media_store {
    media_store_config config;
    bool ready;
    bool uncounted;
    media_usage used;
    media_promise promised[MEDIA_OPENS_MAX];
    ports_kfs_dirent_t listing[MEDIA_LISTING];
    unsigned char chunk[MEDIA_CHUNK_BYTES];
    media_window work;
} media_store;

typedef struct media_part_id {
    uint32_t upload;
    uint32_t part;
} media_part_id;

typedef struct media_stored {
    uint64_t bytes;
    uint32_t part_count;
    uint64_t added;
    media_type type;
    bool staging_left;
    unsigned char whole[MEDIA_HASH_BYTES];
    unsigned char parts[MEDIA_PARTS_MAX][MEDIA_HASH_BYTES];
} media_stored;

typedef struct media_finish {
    uint64_t total;
    uint32_t upload;
    uint32_t count;
    uint32_t stored;
    uint32_t removed;
    _Alignas(8) unsigned char hashing[MEDIA_HASH_STATE_BYTES];
} media_finish;

typedef struct media_answer {
    media_answer_kind kind;
    media_type type;
    media_method allow;
    uint16_t status;
    bool closing;
    bool original;
    uint32_t number;
    uint64_t body_bytes;
    uint64_t first;
    uint64_t total;
} media_answer;

__attribute__((warn_unused_result)) media_route media_path_parse(const unsigned char *bytes, size_t len, media_path *path);

__attribute__((warn_unused_result)) media_head_rc media_head_check(const media_site *site, media_head *head, media_work *work, media_request *request);

__attribute__((warn_unused_result)) media_range media_range_parse(const unsigned char *bytes, size_t len);
__attribute__((warn_unused_result)) media_span media_range_apply(media_range range, uint64_t total);

__attribute__((warn_unused_result)) media_type media_sniff(const unsigned char *bytes, size_t len);
__attribute__((warn_unused_result)) bool media_type_is_image(media_type type);
__attribute__((warn_unused_result)) bool media_type_is_video(media_type type);

__attribute__((warn_unused_result)) bool media_store_init(media_store *store, const media_store_config *config);
__attribute__((warn_unused_result)) media_outcome media_admit(media_store *store, uint32_t upload, uint64_t bytes);
void media_release(media_store *store, uint32_t upload);
__attribute__((warn_unused_result)) media_outcome media_part_write(media_store *store, media_part_id target, const unsigned char *body, size_t len);
__attribute__((warn_unused_result)) media_outcome media_done(media_store *store, uint32_t upload, uint32_t part_count, media_stored *stored);
__attribute__((warn_unused_result)) media_outcome media_finish_begin(media_store *store, media_finish *finish, media_stored *stored);
__attribute__((warn_unused_result)) media_outcome media_finish_step(media_store *store, media_finish *finish, media_stored *stored);
__attribute__((warn_unused_result)) bool media_finish_ended(const media_finish *finish);
__attribute__((warn_unused_result)) media_outcome media_sweep(media_store *store, const uint32_t *open, uint32_t open_count);
__attribute__((warn_unused_result)) bool media_part_read(const media_store *store, const unsigned char *hash, media_window *window, size_t *bytes);
__attribute__((warn_unused_result)) media_outcome media_drop(media_store *store, const unsigned char *hash);
__attribute__((warn_unused_result)) media_outcome media_erase(media_store *store, const unsigned char *hash);
__attribute__((warn_unused_result)) media_outcome media_sure(media_store *store);
void media_reap_begin(media_reap *reap);
__attribute__((warn_unused_result)) media_outcome media_reap_step(media_store *store, media_reap *reap, const media_index *unwanted);
__attribute__((warn_unused_result)) media_outcome media_clear(media_store *store);
__attribute__((warn_unused_result)) media_outcome media_orphans(media_store *store, const media_index *index, media_usage *orphans);

__attribute__((warn_unused_result)) size_t media_answer_write(const media_answer *answer, unsigned char *out, size_t capacity);

#endif
