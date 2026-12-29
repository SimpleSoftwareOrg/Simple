#define _GNU_SOURCE
#include <dlfcn.h>
#include <errno.h>
#include <fcntl.h>
#include <link.h>
#include <stdio.h>
#include <sys/auxv.h>
#include <sys/mman.h>
#include <sys/sendfile.h>
#include <sys/stat.h>
#include <unistd.h>

#include "lib/io/posix_dl/src/sys.h"

enum { PATH_CAP = 32, ALL_SEALS = F_SEAL_SEAL | F_SEAL_SHRINK | F_SEAL_GROW | F_SEAL_WRITE };

bool pdl_sys_has_loader(void) {
    return getauxval(AT_BASE) != 0;
}

static bool copy_all(int target, int source, size_t size) {
    off_t offset = 0;
    while ((size_t)offset < size) {
        ssize_t moved = sendfile(target, source, &offset, size - (size_t)offset);
        if (moved < 0 && errno == EINTR) continue;
        if (moved <= 0) return false;
    }
    return true;
}

int32_t pdl_sys_sealed_copy(int32_t source, size_t most, size_t *size) {
    struct stat state;
    if (fstat(source, &state) != 0 || !S_ISREG(state.st_mode) || state.st_size < 0) return -1;
    *size = (size_t)state.st_size;
    int target = memfd_create("part", MFD_CLOEXEC | MFD_ALLOW_SEALING);
    if (target < 0) return -1;
    if (*size > most) return target;
    if (copy_all(target, source, *size) && fcntl(target, F_ADD_SEALS, ALL_SEALS) == 0) return target;
    (void)close(target);
    return -1;
}

void *pdl_sys_map(int32_t copy, size_t size) {
    errno = 0;
    void *bytes = mmap(NULL, size, PROT_READ, MAP_PRIVATE, copy, 0);
    return errno == 0 ? bytes : NULL;
}

void pdl_sys_unmap(void *bytes, size_t size) {
    (void)munmap(bytes, size);
}

void *pdl_sys_load(int32_t copy) {
    char path[PATH_CAP];
    int length = snprintf(path, sizeof path, "/proc/self/fd/%d", copy);
    if (length <= 0 || (size_t)length >= sizeof path) return NULL;
    void *known = dlopen(path, RTLD_NOW | RTLD_NOLOAD);
    if (known != NULL) {
        (void)dlclose(known);
        return NULL;
    }
    return dlopen(path, RTLD_NOW | RTLD_LOCAL);
}

static bool is_table_of(void *handle, const void *address, size_t least) {
    struct link_map *own = NULL;
    void *owner = NULL;
    void *entry = NULL;
    Dl_info found;
    if (dlinfo(handle, RTLD_DI_LINKMAP, &own) != 0) return false;
    if (dladdr1(address, &found, &owner, RTLD_DL_LINKMAP) == 0 || owner != own) return false;
    if (dladdr1(address, &found, &entry, RTLD_DL_SYMENT) == 0 || entry == NULL) return false;
    const ElfW(Sym) *symbol = entry;
    return found.dli_saddr == address && ELF64_ST_TYPE(symbol->st_info) == STT_OBJECT && symbol->st_size >= least;
}

const void *pdl_sys_symbol(void *handle, const char *name, size_t least) {
    const void *address = dlsym(handle, name);
    return address != NULL && is_table_of(handle, address, least) ? address : NULL;
}

bool pdl_sys_unload(void *handle) {
    return dlclose(handle) == 0;
}

void pdl_sys_drop(int32_t copy) {
    (void)close(copy);
}

const char *pdl_sys_reason(void) {
    const char *told = dlerror();
    return told != NULL ? told : "the loader still knows a file of this name";
}
