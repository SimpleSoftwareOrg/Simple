#ifndef LIB_RT_RAWFILE_TESTS_RAWFILE_WALK_MODEL_H
#define LIB_RT_RAWFILE_TESTS_RAWFILE_WALK_MODEL_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/rt/rawfile/rawfile.h"

enum {
    WALK_MODEL_SEEN = 4096,
    WALK_MODEL_IMAGE_BYTES = 768 * 1024
};

typedef struct walk_model_image {
    _Alignas(8) unsigned char bytes[WALK_MODEL_IMAGE_BYTES];
    uint32_t size;
    uint32_t group_max;
    uint64_t value;
    uint64_t number;
    uint64_t next_seq;
} walk_model_image;

typedef struct walk_model_seen {
    uint64_t offset;
    uint64_t group;
    uint64_t seq;
    uint32_t size;
    uint32_t type;
} walk_model_seen;

typedef struct walk_model_answer {
    const walk_model_image *image;
    walk_model_seen seen[WALK_MODEL_SEEN];
    uint32_t count;
    uint32_t wrong_bytes;
    rawfile_rc result;
    uint64_t groups;
    uint64_t end;
    uint64_t torn_bytes;
} walk_model_answer;

__attribute__((warn_unused_result)) bool walk_model_start(walk_model_image *image);
__attribute__((warn_unused_result)) bool walk_model_group(walk_model_image *image, uint32_t events, uint32_t len);
__attribute__((warn_unused_result)) uint32_t walk_model_group_bytes(uint32_t events, uint32_t len);

__attribute__((warn_unused_result)) bool walk_model_visit(void *context, const rawfile_record *record);
void walk_model_expect(const walk_model_image *image, walk_model_answer *answer);
__attribute__((warn_unused_result)) bool walk_model_same(const walk_model_answer *expected, const walk_model_answer *actual);
__attribute__((warn_unused_result)) bool walk_model_prefix(const walk_model_answer *expected, const walk_model_answer *actual);

#endif
