#ifndef LIB_DRV_OUTINDEX_TESTS_OUTINDEX_KIT_H
#define LIB_DRV_OUTINDEX_TESTS_OUTINDEX_KIT_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/drv/outindex/outindex.h"
#include "lib/sim/simfs/simfs.h"

enum { OUTKIT_PROCESSES = 3, OUTKIT_LOCKS = 4, OUTKIT_STRANGERS = 64, OUTKIT_FILES = 80, OUTKIT_CONTENT = 100663296, OUTKIT_ROW_BYTES = 104 };

void outkit_reset(void);
__attribute__((warn_unused_result)) outindex_rc outkit_open(size_t process);
void outkit_die(size_t process);
__attribute__((warn_unused_result)) outindex *outkit_index(size_t process);
__attribute__((warn_unused_result)) uint64_t outkit_now(void);
void outkit_stop_clock(void);
__attribute__((warn_unused_result)) bool outkit_occupy(size_t stranger, const char *name);

__attribute__((warn_unused_result)) outindex_digest outkit_digest(uint64_t number);
__attribute__((warn_unused_result)) outindex_result outkit_result(uint64_t number);
__attribute__((warn_unused_result)) outindex_rc outkit_add(size_t process, uint64_t number);
__attribute__((warn_unused_result)) bool outkit_finds(size_t process, uint64_t number);

__attribute__((warn_unused_result)) simfs_t *outkit_disk(void);
__attribute__((warn_unused_result)) bool outkit_fault(simfs_fault_kind_t kind, uint64_t arg);
__attribute__((warn_unused_result)) size_t outkit_size(const char *name);
__attribute__((warn_unused_result)) size_t outkit_read(const char *name, uint8_t *bytes, size_t capacity);
__attribute__((warn_unused_result)) uint64_t outkit_sum(const uint8_t *bytes, size_t count);
void outkit_seal(outindex_row *row);
__attribute__((warn_unused_result)) outindex_row outkit_head(uint64_t generation);
__attribute__((warn_unused_result)) bool outkit_write(const char *name, const uint8_t *bytes, size_t count);

#endif
