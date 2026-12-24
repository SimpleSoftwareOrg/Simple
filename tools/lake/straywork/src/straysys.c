#include "tools/lake/straywork/straysys.h"

#include <dirent.h>
#include <errno.h>
#include <stddef.h>

#include "lib/base/core/parse.h"

static bool straysys_add(const char *name, uint32_t *into, uint32_t capacity, uint32_t *count) {
    uint64_t number = 0;
    if (!core_parse_u64(core_str_from_cstr(name), &number)) {
        return true;
    }
    if (number > UINT32_MAX || *count == capacity || (*count > 0u && into[*count - 1u] >= number)) {
        return false;
    }
    into[*count] = number & UINT32_MAX;
    ++*count;
    return true;
}

bool straysys_processes(void *ctx, uint32_t *into, uint32_t capacity, uint32_t *count) {
    DIR *folder = opendir("/proc");
    const struct dirent *entry;
    bool whole = folder != NULL;
    (void)ctx;
    *count = 0;
    while (whole) {
        errno = 0;
        entry = readdir(folder);
        if (entry == NULL) {
            whole = errno == 0;
            break;
        }
        whole = straysys_add(entry->d_name, into, capacity, count);
    }
    if (folder != NULL) {
        (void)closedir(folder);
    }
    return whole;
}
