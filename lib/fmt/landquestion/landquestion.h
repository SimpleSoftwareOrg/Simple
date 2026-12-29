#ifndef LIB_FMT_LANDQUESTION_LANDQUESTION_H
#define LIB_FMT_LANDQUESTION_LANDQUESTION_H

#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"

enum { LANDQUESTION_DIGEST_BYTES = 32, LANDQUESTION_TEXT_BYTES = 1024 };

typedef enum landquestion_use { LANDQUESTION_LATEST = 1, LANDQUESTION_GOOD, LANDQUESTION_ONE } landquestion_use;

typedef enum landquestion_refusal {
    LANDQUESTION_FINE = 0,
    LANDQUESTION_UNKNOWN_FORM,
    LANDQUESTION_LINE_MISSING,
    LANDQUESTION_LINE_TWICE,
    LANDQUESTION_WRONG_ORDER,
    LANDQUESTION_LINE_UNKNOWN,
    LANDQUESTION_LINE_CUT,
    LANDQUESTION_TEXT_AFTER_END,
    LANDQUESTION_NO_NUMBER,
    LANDQUESTION_NO_USE,
    LANDQUESTION_NO_TREE,
    LANDQUESTION_NO_DIGEST,
    LANDQUESTION_COUNT_AND_DIGEST_DIFFER,
    LANDQUESTION_NO_ROOM,
    LANDQUESTION_NO_HASH
} landquestion_refusal;

typedef struct landquestion_digest {
    uint8_t bytes[LANDQUESTION_DIGEST_BYTES];
} landquestion_digest;

typedef struct landquestion {
    core_str_t tree;
    core_str_t tree_ahead;
    uint64_t target_count;
    landquestion_digest targets;
    uint64_t required_checks_ahead;
    uint64_t gone_count;
    landquestion_digest gone;
    landquestion_digest rules_ahead;
    landquestion_digest image_ahead;
    landquestion_digest program_ahead;
    landquestion_digest judge;
    landquestion_digest digest;
    uint32_t use;
} landquestion;

__attribute__((warn_unused_result)) landquestion_refusal landquestion_write(core_buf_t *into, landquestion *question);
__attribute__((warn_unused_result)) landquestion_refusal landquestion_read(core_str_t text, landquestion *question);

#endif
