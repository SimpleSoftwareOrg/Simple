#ifndef LIB_VIEW_DIFFROWS_TESTS_DIFFROWS_KIT_H
#define LIB_VIEW_DIFFROWS_TESTS_DIFFROWS_KIT_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/view/diffrows/diffrows.h"

enum { KIT_STEPS = 400, KIT_WORDS = 12, KIT_WINDOW = 2000, KIT_CHANGE_BYTES = 32768 };

typedef struct kit_change {
    diffrows_kind kinds[KIT_STEPS];
    uint8_t words[KIT_STEPS];
    uint32_t count;
    uint32_t context;
    bool old_open;
    bool new_open;
    bool bare_blanks;
} kit_change;

typedef struct kit_file {
    uint8_t words[KIT_STEPS];
    uint32_t count;
    bool open;
} kit_file;

void diffrows_kit_settle(kit_change *change);
void diffrows_kit_file_of(const kit_change *change, diffrows_kind left_out, kit_file *file);
void diffrows_kit_write(const kit_change *change, core_buf_t *patch);

__attribute__((warn_unused_result)) bool diffrows_kit_rows_fit(const diffrows *rows, const kit_file *old_file, const kit_file *new_file);
__attribute__((warn_unused_result)) bool diffrows_kit_goes_back(const diffrows *rows, uint32_t stride);
__attribute__((warn_unused_result)) bool diffrows_kit_windows_fit(const diffrows *rows, uint32_t size);
__attribute__((warn_unused_result)) uint32_t diffrows_kit_unfold_all(diffrows *rows);

__attribute__((warn_unused_result)) const diffrows_line *diffrows_kit_line(const diffrows *rows, uint32_t row);
__attribute__((warn_unused_result)) diffrows_result diffrows_kit_index(diffrows *rows, const char *patch);

#endif
