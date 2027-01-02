#ifndef LIB_DRV_HTTPS_BLOBENC_HTTPS_BLOBENC_H
#define LIB_DRV_HTTPS_BLOBENC_HTTPS_BLOBENC_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/mod/outcall/catalog/outcall_catalog.h"

typedef enum {
    HTTPS_BLOB_OK = 0,
    HTTPS_BLOB_MALFORMED,
    HTTPS_BLOB_MISSING,
    HTTPS_BLOB_LENGTH,
    HTTPS_BLOB_INVALID_UTF8,
    HTTPS_BLOB_TOO_LONG
} https_blob_rc;

typedef struct https_blob_sink {
    unsigned char *bytes;
    size_t used;
    size_t limit;
} https_blob_sink;

__attribute__((warn_unused_result)) bool https_blob_put_bytes(https_blob_sink *sink, const unsigned char *data, size_t len);
__attribute__((warn_unused_result)) bool https_blobs_valid(const outcall_request_blobs *fixed);
__attribute__((warn_unused_result)) bool https_blob_path_segment_ok(core_str_t segment);
__attribute__((warn_unused_result)) https_blob_rc https_encode_blob(uint8_t encoding, core_str_t source, https_blob_sink *sink);

#endif
