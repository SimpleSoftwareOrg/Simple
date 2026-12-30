#ifndef SYSTEMS_FACTORY_WORK_RUN_DISK_WORDS_DISK_WORDS_H
#define SYSTEMS_FACTORY_WORK_RUN_DISK_WORDS_DISK_WORDS_H

#include <stdint.h>

#include "lib/base/core/buf.h"
#include "systems/factory_work/run/disk_book/disk_book.h"

enum { DISK_WORDS_BYTES = 8000 };

typedef struct disk_words_view {
    const disk_book *book;
    int64_t now_us;
    int64_t last_read_us;
    uint8_t watch;
    uint8_t failures;
    uint8_t looking;
} disk_words_view;

void disk_words_say(core_buf_t *text, const disk_words_view *view);
__attribute__((warn_unused_result)) const char *disk_words_label(uint8_t label);
__attribute__((warn_unused_result)) const char *disk_words_reason(uint8_t reason);

#endif
