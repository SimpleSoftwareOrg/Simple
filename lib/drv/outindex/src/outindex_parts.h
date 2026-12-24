#ifndef LIB_DRV_OUTINDEX_SRC_OUTINDEX_PARTS_H
#define LIB_DRV_OUTINDEX_SRC_OUTINDEX_PARTS_H

#include "lib/drv/outindex/outindex.h"

typedef enum outindex_kind { OUTINDEX_HEAD = 1, OUTINDEX_RESULT, OUTINDEX_USED, OUTINDEX_GONE, OUTINDEX_SLOT } outindex_kind;

enum { OUTINDEX_NAME_BYTES = 16 };

typedef struct outindex_visit {
    outindex_rc said;
    bool opened;
} outindex_visit;

uint64_t outindex_sum(const void *bytes, size_t count);
void outindex_seal(outindex_row *row);
outindex_row outindex_head(uint64_t generation);
bool outindex_is_head(const outindex_row *row);
void outindex_table_clear(outindex *index);
const outindex_row *outindex_table_find(const outindex *index, const outindex_digest *key);
bool outindex_table_apply(outindex *index, const outindex_row *row);

outindex_rc outindex_said(ports_kfs_err_t said);
outindex_rc outindex_catch_up(outindex *index);
outindex_rc outindex_push(outindex *index, outindex_row row);
outindex_rc outindex_flush(outindex *index);

outindex_visit outindex_enter(outindex *index);
outindex_rc outindex_leave(outindex *index, outindex_visit visit);
core_str_t outindex_name(char text[OUTINDEX_NAME_BYTES], const char *word, uint32_t number);
outindex_rc outindex_lock(outindex *index, ports_lock_t lock, core_str_t name, uint64_t wait_ms);
void outindex_unlock(ports_lock_t lock);

#endif
