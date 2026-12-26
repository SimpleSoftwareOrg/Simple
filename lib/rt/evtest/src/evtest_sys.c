#include <fcntl.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <sys/ioctl.h>
#include <sys/mman.h>
#include <unistd.h>

#include "lib/rt/evtest/src/evtest_internal.h"

extern int32_t madvise(void *place, size_t count, int32_t advice);

enum { SYS_DROP = 4, SYS_ORDER_BYTES = 96, SYS_RUN_BYTES = 24 };

typedef struct sys_order {
    uint64_t size;
    uint64_t flags;
    uint64_t start;
    uint64_t end;
    uint64_t walk_end;
    evtest_page_run *runs;
    uint64_t run_count;
    uint64_t most_pages;
    uint64_t inverted;
    uint64_t all_of;
    uint64_t any_of;
    uint64_t returned;
} sys_order;

_Static_assert(sizeof(sys_order) == SYS_ORDER_BYTES, "the order of a page scan has 96 bytes");
_Static_assert(sizeof(evtest_page_run) == SYS_RUN_BYTES, "a run of pages has 24 bytes");

int32_t evtest_sys_pages_open(void) {
    int32_t file = open("/proc/self/pagemap", O_RDONLY | __O_CLOEXEC);
    return file < 0 ? EVTEST_NO_FILE : file;
}

void evtest_sys_pages_close(int32_t file) {
    (void)close(file);
}

uint32_t evtest_sys_pages_scan(int32_t file, const evtest_page_scan *scan, evtest_page_run *runs, uint32_t cap) {
    sys_order order = {.size = sizeof order, .start = scan->start, .end = scan->end, .runs = runs, .run_count = cap,
                       .inverted = scan->zero ? 0 : EVTEST_ZERO_MARK, .all_of = EVTEST_ZERO_MARK,
                       .returned = EVTEST_ZERO_MARK};
    int32_t found = ioctl(file, _IOWR('f', 16, sys_order), &order);
    return found < 0 || (uint32_t)found > cap ? 0 : (uint32_t)found;
}

bool evtest_sys_pages_drop(unsigned char *bytes, uint64_t count) {
    return madvise(bytes, count, SYS_DROP) == 0;
}
