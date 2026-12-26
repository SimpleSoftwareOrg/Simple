#ifndef LIB_DRV_OUTINDEX_TESTS_OUTINDEX_KIT_H
#define LIB_DRV_OUTINDEX_TESTS_OUTINDEX_KIT_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/drv/outindex/outindex.h"
#include "lib/sim/simfs/simfs.h"

enum { OUTKIT_PROCESSES = 3, OUTKIT_LOCKS = 4, OUTKIT_STRANGERS = 64, OUTKIT_FILES = 80, OUTKIT_CONTENT = 100663296, OUTKIT_ROW_BYTES = 104 };

void outkit_reset(void);
outindex_rc outkit_open(size_t process);
void outkit_die(size_t process);
outindex *outkit_index(size_t process);
uint64_t outkit_now(void);
void outkit_stop_clock(void);
bool outkit_occupy(size_t stranger, const char *name);

outindex_digest outkit_digest(uint64_t number);
outindex_result outkit_result(uint64_t number);
outindex_rc outkit_add(size_t process, uint64_t number);
bool outkit_finds(size_t process, uint64_t number);

simfs_t *outkit_disk(void);
bool outkit_fault(simfs_fault_kind_t kind, uint64_t arg);
size_t outkit_size(const char *name);
size_t outkit_read(const char *name, uint8_t *bytes, size_t capacity);
uint64_t outkit_sum(const uint8_t *bytes, size_t count);
void outkit_seal(outindex_row *row);
outindex_row outkit_head(uint64_t generation);
bool outkit_write(const char *name, const uint8_t *bytes, size_t count);

#endif
