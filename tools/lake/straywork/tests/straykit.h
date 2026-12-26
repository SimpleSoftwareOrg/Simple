#ifndef TOOLS_LAKE_STRAYWORK_TESTS_STRAYKIT_H
#define TOOLS_LAKE_STRAYWORK_TESTS_STRAYKIT_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/base/ports/ports.h"
#include "tools/hwmeter/hwread.h"

typedef struct straykit_process {
    uint32_t process;
    char state;
    const char *name;
    const char *group;
    const char *vanish;
    uint64_t ticks;
    uint64_t start;
    uint64_t peak_kib;
} straykit_process;

extern const hwread_ops straykit_reading;

void straykit_clear(void);
straykit_process *straykit_put(uint32_t process, const char *name, const char *group);
straykit_process *straykit_find(uint64_t process);
void straykit_drop(uint32_t process);
void straykit_busy(uint64_t ticks);
bool straykit_processes(void *ctx, uint32_t *into, uint32_t capacity, uint32_t *count);
uint32_t straykit_reads(void);
bool straykit_asked_for_more(void);

ports_kfs_t straykit_folder(void);
ports_kfs_t straykit_again(void);
void straykit_full(bool full);
void straykit_write(const char *name, const char *text);
void straykit_remove(const char *name);
bool straykit_has(const char *name);
const char *straykit_text(const char *name);

#endif
