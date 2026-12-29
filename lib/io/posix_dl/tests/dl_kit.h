#ifndef LIB_IO_POSIX_DL_TESTS_DL_KIT_H
#define LIB_IO_POSIX_DL_TESTS_DL_KIT_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/io/posix_dl/posix_dl.h"

typedef struct dl_kit_part {
    const unsigned char *bytes;
    size_t size;
} dl_kit_part;

typedef struct dl_kit_order {
    pdl_order order;
    uint8_t digest[PDL_DIGEST_BYTES];
    uint32_t numbers[2];
} dl_kit_order;

typedef struct dl_kit_known {
    void *libc;
    void *program;
    const void *table;
    const void *function;
} dl_kit_known;

__attribute__((warn_unused_result)) dl_kit_part dl_kit_add(void);
__attribute__((warn_unused_result)) dl_kit_part dl_kit_times(void);
__attribute__((warn_unused_result)) int32_t dl_kit_file(dl_kit_part part);
__attribute__((warn_unused_result)) int32_t dl_kit_move(int32_t file, int32_t wanted);
__attribute__((warn_unused_result)) bool dl_kit_rewrite(int32_t file, dl_kit_part part);
__attribute__((warn_unused_result)) bool dl_kit_resize(int32_t file, size_t size);
__attribute__((warn_unused_result)) bool dl_kit_flip(int32_t file, size_t place);
__attribute__((warn_unused_result)) bool dl_kit_shown_to_all(const char *name);
__attribute__((warn_unused_result)) bool dl_kit_know(dl_kit_known *known);
__attribute__((warn_unused_result)) bool dl_kit_forget(const dl_kit_known *known);
__attribute__((warn_unused_result)) int32_t dl_kit_open_copy(dl_kit_part part);
void dl_kit_ask(dl_kit_order *asked, int32_t source, dl_kit_part part);
__attribute__((warn_unused_result)) uint32_t dl_kit_copies_mapped(void);
__attribute__((warn_unused_result)) uint32_t dl_kit_descriptors(void);
void dl_kit_shut(int32_t file);

#endif
