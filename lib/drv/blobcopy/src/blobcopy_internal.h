#ifndef LIB_DRV_BLOBCOPY_SRC_BLOBCOPY_INTERNAL_H
#define LIB_DRV_BLOBCOPY_SRC_BLOBCOPY_INTERNAL_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/drv/blobcopy/blobcopy.h"

enum {
    BLOBCOPY_NAME_BYTES = 64,
    BLOBCOPY_NAME_ROOM = 65,
    BLOBCOPY_SIZE_BYTES = 8
};

__attribute__((warn_unused_result)) core_str_t blobcopy_name(char name[BLOBCOPY_NAME_ROOM], const unsigned char digest[LISTFRAME_DIGEST_BYTES]);

__attribute__((warn_unused_result)) bool blobcopy_is_zero(const unsigned char digest[LISTFRAME_DIGEST_BYTES]);

__attribute__((warn_unused_result)) bool blobcopy_is_empty(const unsigned char digest[LISTFRAME_DIGEST_BYTES]);

__attribute__((warn_unused_result)) bool blobcopy_probe(ports_kfs_t store, const unsigned char digest[LISTFRAME_DIGEST_BYTES], bool *there, size_t *size);

__attribute__((warn_unused_result)) bool blobcopy_there(const blobcopy *copy, uint16_t folder, const unsigned char digest[LISTFRAME_DIGEST_BYTES], bool *there);

void blobcopy_sweep_parts(blobcopy *copy);

__attribute__((warn_unused_result)) blobcopy_list *blobcopy_list_mut(blobcopy *copy, uint32_t list);

__attribute__((warn_unused_result)) const blobcopy_list *blobcopy_list_of(const blobcopy *copy, uint32_t list);

void blobcopy_tell_once(blobcopy *copy, blobcopy_file *file, blobcopy_says what);

void blobcopy_end_transfers_of(blobcopy *copy, uint32_t list);

void blobcopy_end_cut_transfers(blobcopy *copy, uint32_t list);

__attribute__((warn_unused_result)) bool blobcopy_file_needed(const blobcopy *copy, const char *name, uint32_t name_len);

void blobcopy_queue_ask(blobcopy *copy, uint32_t machine, const listframe_ask *ask);

void blobcopy_answer_asks(blobcopy *copy, uint32_t *left);

void blobcopy_again(blobcopy *copy, uint64_t now_ms);

void blobcopy_begin(blobcopy *copy, uint64_t now_ms);

void blobcopy_send_asks(blobcopy *copy, uint64_t now_ms, uint32_t *left);

void blobcopy_take(blobcopy *copy, uint32_t machine, const listframe *frame);

#endif
