#ifndef LIB_DRV_BLOBS_SRC_BLOBS_INTERNAL_H
#define LIB_DRV_BLOBS_SRC_BLOBS_INTERNAL_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/drv/blobs/blobs.h"

enum { BLOBS_STREAM_FREE = 0, BLOBS_STREAM_OPEN = 1 };

enum { BLOBS_FINAL_NAME_BYTES = 64, BLOBS_PART_NAME_BYTES = 26, BLOBS_PART_PREFIX_BYTES = 5, BLOBS_NO_ROW = 0xFF };

typedef struct blobs_name {
    char text[BLOBS_FINAL_NAME_BYTES + 1];
} blobs_name;

__attribute__((warn_unused_result)) bool blobs_hash(const unsigned char *bytes, uint32_t len, unsigned char *hash);
__attribute__((warn_unused_result)) core_str_t blobs_final_name(blobs_name *name, const unsigned char *hash);
__attribute__((warn_unused_result)) core_str_t blobs_part_name(blobs_name *name, uint16_t system, uint64_t stream);
__attribute__((warn_unused_result)) bool blobs_is_part_name(const char *text, uint32_t len);
__attribute__((warn_unused_result)) uint8_t blobs_row_taking(const blobs *store, uint16_t system, uint16_t kind, bool *is_close);
__attribute__((warn_unused_result)) uint8_t blobs_row_storing(const blobs *store, uint16_t system, uint16_t kind);

__attribute__((warn_unused_result)) bool blobs_room(blobs *store, uint32_t len);
__attribute__((warn_unused_result)) bool blobs_keep(blobs *store, const unsigned char *bytes, uint32_t len, const unsigned char *hash);
__attribute__((warn_unused_result)) bool blobs_sweep(blobs *store);

__attribute__((warn_unused_result)) io_blob_stored blobs_stored_record(uint64_t stream, uint64_t bytes, uint16_t system, uint8_t source);
void blobs_answer(blobs *store, uint8_t row, const io_blob_stored *record);
void blobs_answers_flush(blobs *store);

__attribute__((warn_unused_result)) bool blobs_take(void *self, const evhost_delivery *delivery);
void blobs_end_stream(blobs *store, blobs_stream *slot, uint8_t outcome);
void blobs_expire(blobs *store, uint32_t away_ms);
__attribute__((warn_unused_result)) uint32_t blobs_due_ms(const blobs *store);

#endif
