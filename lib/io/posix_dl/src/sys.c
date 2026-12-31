#define _GNU_SOURCE
#include <dlfcn.h>
#include <errno.h>
#include <fcntl.h>
#include <link.h>
#include <string.h>
#include <sys/auxv.h>
#include <sys/mman.h>
#include <sys/sendfile.h>
#include <sys/stat.h>
#include <unistd.h>

#include "lib/io/posix_dl/src/sys.h"

enum { PAGE = 4096 };
enum { ALL_SEALS = F_SEAL_SEAL | F_SEAL_SHRINK | F_SEAL_GROW | F_SEAL_WRITE };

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

int32_t pdl_sys_sealed_copy(int32_t source, const char *label, size_t most, size_t *size) {
    struct stat state;
    if (fstat(source, &state) != 0 || !S_ISREG(state.st_mode) || state.st_size < 0) return -1;
    *size = (size_t)state.st_size;
    int target = memfd_create(label, MFD_CLOEXEC | MFD_ALLOW_SEALING);
    if (target < 0) return -1;
    if (*size > most) return target;
    if (copy_all(target, source, *size) && fcntl(target, F_ADD_SEALS, ALL_SEALS) == 0) return target;
    (void)close(target);
    return -1;
}

bool pdl_sys_is_sealed(int32_t copy, size_t size) {
    struct stat state;
    int seals = fcntl(copy, F_GET_SEALS);
    if (seals < 0 || (seals & ALL_SEALS) != ALL_SEALS) return false;
    return fstat(copy, &state) == 0 && state.st_size > 0 && (size_t)state.st_size == size;
}

void *pdl_sys_map(int32_t copy, size_t size) {
    errno = 0;
    void *bytes = mmap(NULL, size, PROT_READ, MAP_PRIVATE, copy, 0);
    return errno == 0 ? bytes : NULL;
}

void pdl_sys_unmap(void *bytes, size_t size) {
    (void)munmap(bytes, size);
}

bool pdl_sys_is_table(void *handle, const void *address, size_t least) {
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

void pdl_sys_drop(int32_t copy) {
    (void)close(copy);
}

void pdl_sys_never_again(pdl_span place) {
    if (place.start >= place.end) return;
    const uintptr_t first = place.start / PAGE * PAGE;
    const uintptr_t pages = (place.end - first + PAGE - 1u) / PAGE;
    void *wanted = NULL;
    void *got;
    memcpy(&wanted, &first, sizeof wanted);
    errno = 0;
    got = mmap(wanted, pages * PAGE, PROT_NONE, MAP_PRIVATE | MAP_ANONYMOUS | MAP_NORESERVE | MAP_FIXED_NOREPLACE, -1, 0);
    if (errno == 0 && got != wanted) (void)munmap(got, pages * PAGE);
}
