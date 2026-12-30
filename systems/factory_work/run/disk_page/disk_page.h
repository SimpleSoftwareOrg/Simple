#ifndef SYSTEMS_FACTORY_WORK_RUN_DISK_PAGE_DISK_PAGE_H
#define SYSTEMS_FACTORY_WORK_RUN_DISK_PAGE_DISK_PAGE_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/base/core/buf.h"
#include "lib/fmt/jw/jw.h"
#include "systems/factory_work/run/disk_words/disk_words.h"

enum {
    DISK_PAGE_WORDS = 256,
    DISK_PAGE_BYTES = 5888,
    DISK_PAGE_BUTTON_BYTES = 27
};

enum {
    DISK_PAGE_TONE_NONE = 0,
    DISK_PAGE_TONE_PLAIN = 1,
    DISK_PAGE_TONE_WARNING = 2,
    DISK_PAGE_TONE_ERROR = 3
};

typedef struct disk_page_parts {
    bool watched;
    bool places;
    bool note;
    bool folders;
    bool garbage;
} disk_page_parts;

__attribute__((warn_unused_result)) disk_page_parts disk_page_has(const disk_words_view *view);
void disk_page_put(json_writer_t *writer, const disk_words_view *view, core_buf_t *words);
void disk_page_free_text(core_buf_t *text, const disk_words_view *view);
__attribute__((warn_unused_result)) uint8_t disk_page_free(core_buf_t *text, const disk_words_view *view);

#endif
