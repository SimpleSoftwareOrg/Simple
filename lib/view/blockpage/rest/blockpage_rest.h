#ifndef LIB_VIEW_BLOCKPAGE_REST_BLOCKPAGE_REST_H
#define LIB_VIEW_BLOCKPAGE_REST_BLOCKPAGE_REST_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"
#include "lib/view/screenframe/screenframe.h"

enum { BLOCKPAGE_REST_DRAWN = 5, BLOCKPAGE_REST_SOURCE_BYTES = 15 };

typedef struct blockpage_rest_ask {
    const screenframe_source *rows;
    const json_value_t *source_value;
    core_str_t key;
    core_str_t source;
    core_str_t list;
    uint32_t shown;
    bool next_answered;
    bool ends_here;
    bool first;
    uint8_t reserved[1];
} blockpage_rest_ask;

typedef struct blockpage_rest_out {
    core_buf_t *data;
    core_buf_t *words;
    core_buf_t *text;
} blockpage_rest_out;

void blockpage_rest_parts(core_buf_t *out);
__attribute__((warn_unused_result)) uint64_t blockpage_rest_batch(const json_value_t *source_value, uint32_t asked);
void blockpage_rest_button_words(core_buf_t *out, uint64_t left, uint64_t batch, bool known);
void blockpage_rest_sentence(core_buf_t *out, const screenframe_source *rows, uint64_t left, bool known);
__attribute__((warn_unused_result)) uint64_t blockpage_rest_write(const blockpage_rest_ask *ask, blockpage_rest_out *out);

#endif
