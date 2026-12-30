#ifndef LIB_DS_OUTBOOK_OUTBOOK_H
#define LIB_DS_OUTBOOK_OUTBOOK_H

#include <stdbool.h>
#include <stdint.h>

enum {
    OUTBOOK_ROWS = 262144,
    OUTBOOK_DIGEST_BYTES = 32,
    OUTBOOK_FORGOTTEN_S = 86400,
    OUTBOOK_PLACES = 2,
    OUTBOOK_QUEUES = 3
};

typedef enum outbook_place { OUTBOOK_MEMORY, OUTBOOK_DISK } outbook_place;

typedef struct outbook_digest {
    uint8_t bytes[OUTBOOK_DIGEST_BYTES];
} outbook_digest;

typedef struct outbook_row {
    outbook_digest digest;
    uint64_t size;
    uint64_t used_s;
    uint64_t workspace;
    uint32_t pins;
    uint32_t bucket_first;
    uint32_t bucket_after;
    uint32_t spots[2];
    outbook_place place;
    bool going;
    bool kept;
} outbook_row;

_Static_assert(sizeof(outbook_row) == 88, "a row is 88 bytes");

typedef struct outbook_memory {
    outbook_row *rows;
    uint32_t *queues[OUTBOOK_QUEUES];
    uint32_t row_count;
} outbook_memory;

typedef struct outbook {
    outbook_memory memory;
    uint64_t limits[OUTBOOK_PLACES];
    uint64_t held[OUTBOOK_PLACES];
    uint32_t lengths[OUTBOOK_QUEUES];
    uint32_t count;
    uint32_t free;
} outbook;

typedef struct outbook_output {
    outbook_digest digest;
    uint64_t size;
    uint64_t workspace;
    uint64_t used_s;
    outbook_place place;
} outbook_output;

typedef enum outbook_rc {
    OUTBOOK_ADDED,
    OUTBOOK_KNOWN,
    OUTBOOK_OTHER_SIZE,
    OUTBOOK_TOO_LARGE,
    OUTBOOK_FULL
} outbook_rc;

typedef enum outbook_kind { OUTBOOK_NOTHING, OUTBOOK_MOVE, OUTBOOK_DROP } outbook_kind;

typedef struct outbook_order {
    outbook_kind kind;
    outbook_place from;
    outbook_digest digest;
    uint64_t size;
} outbook_order;

void outbook_init(outbook *book, const outbook_memory *memory, const uint64_t limits[OUTBOOK_PLACES]);
__attribute__((warn_unused_result)) outbook_rc outbook_put(outbook *book, const outbook_output *output);
__attribute__((warn_unused_result)) bool outbook_use(outbook *book, const outbook_digest *digest, uint64_t workspace, uint64_t now_s);
__attribute__((warn_unused_result)) bool outbook_pin(outbook *book, const outbook_digest *digest);
__attribute__((warn_unused_result)) bool outbook_unpin(outbook *book, const outbook_digest *digest);
__attribute__((warn_unused_result)) uint32_t outbook_done(outbook *book, uint64_t workspace, const outbook_digest *keep, uint32_t keep_count);
__attribute__((warn_unused_result)) bool outbook_next(const outbook *book, uint64_t now_s, outbook_order *order);
__attribute__((warn_unused_result)) bool outbook_carried(outbook *book, const outbook_order *order);
__attribute__((warn_unused_result)) bool outbook_lose(outbook *book, const outbook_digest *digest);
__attribute__((warn_unused_result)) const outbook_row *outbook_find(const outbook *book, const outbook_digest *digest);

#endif
