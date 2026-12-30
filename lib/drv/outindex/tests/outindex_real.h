#ifndef LIB_DRV_OUTINDEX_TESTS_OUTINDEX_REAL_H
#define LIB_DRV_OUTINDEX_TESTS_OUTINDEX_REAL_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/drv/outindex/outindex.h"
#include "lib/io/posix_clock/posix_clock.h"
#include "lib/io/posix_flock/posix_flock.h"
#include "lib/io/posix_fs/posix_fs.h"

enum { OUTREAL_LOCKS = 4 };

typedef struct outreal {
    posix_fs_t files;
    posix_clock_t clock;
    pflock locks[OUTREAL_LOCKS];
    outindex index;
} outreal;

__attribute__((warn_unused_result)) const char *outreal_folder(void);
__attribute__((warn_unused_result)) bool outreal_begin(void);
__attribute__((warn_unused_result)) bool outreal_end(void);
__attribute__((warn_unused_result)) outindex_rc outreal_open(outreal *real);
void outreal_close(outreal *real);
__attribute__((warn_unused_result)) outindex_digest outreal_digest(uint64_t number);
__attribute__((warn_unused_result)) outindex_result outreal_result(uint64_t number);

#endif
