#define _GNU_SOURCE
#include "lib/io/posix_dl/tests/dl_kit.h"

#include <dirent.h>
#include <dlfcn.h>
#include <stdio.h>
#include <string.h>
#include <sys/mman.h>
#include <unistd.h>

#include "lib/fmt/sha256/sha256.h"
#include "lib/io/posix_dl/add_file_bytes.h"
#include "lib/io/posix_dl/tests/part.h"
#include "lib/io/posix_dl/times_file_bytes.h"

enum { LINE_CAP = 256 };

dl_kit_part dl_kit_add(void) { return (dl_kit_part){add_file_bytes, add_file_bytes_len}; }

dl_kit_part dl_kit_times(void) { return (dl_kit_part){times_file_bytes, times_file_bytes_len}; }

bool dl_kit_rewrite(int32_t file, dl_kit_part part) {
    return ftruncate(file, 0) == 0 && pwrite(file, part.bytes, part.size, 0) == (ssize_t)part.size;
}

bool dl_kit_resize(int32_t file, size_t size) { return ftruncate(file, (off_t)size) == 0; }

bool dl_kit_flip(int32_t file, size_t place) {
    unsigned char byte = 0;
    if (pread(file, &byte, 1, (off_t)place) != 1) return false;
    byte ^= 1u;
    return pwrite(file, &byte, 1, (off_t)place) == 1;
}

bool dl_kit_shown_to_all(const char *name) { return dlsym(RTLD_DEFAULT, name) != NULL; }

bool dl_kit_know(dl_kit_known *known) {
    known->libc = dlopen("libc.so.6", RTLD_NOW | RTLD_NOLOAD);
    known->program = dlopen(NULL, RTLD_NOW);
    if (known->libc == NULL || known->program == NULL) return false;
    known->table = dlsym(known->libc, "program_invocation_name");
    known->function = dlsym(known->libc, "getpid");
    return known->table != NULL && known->function != NULL;
}

bool dl_kit_forget(const dl_kit_known *known) { return dlclose(known->libc) == 0 && dlclose(known->program) == 0; }

int32_t dl_kit_open_copy(dl_kit_part part) {
    int copy = memfd_create("part", MFD_CLOEXEC | MFD_ALLOW_SEALING);
    return copy >= 0 && dl_kit_rewrite(copy, part) ? copy : -1;
}

int32_t dl_kit_file(dl_kit_part part) {
    int file = memfd_create("source", MFD_CLOEXEC);
    if (file >= 0 && dl_kit_rewrite(file, part)) return file;
    return -1;
}

int32_t dl_kit_move(int32_t file, int32_t wanted) {
    int32_t moved = dup2(file, wanted);
    if (file != wanted) dl_kit_shut(file);
    return moved;
}

void dl_kit_ask(dl_kit_order *asked, int32_t source, dl_kit_part part) {
    memset(asked, 0, sizeof *asked);
    asked->numbers[0] = PART_CONTRACT;
    asked->numbers[1] = sizeof(part_table);
    if (!sha256_of(part.bytes, part.size, asked->digest)) return;
    asked->order = (pdl_order){.source = source, .digest = asked->digest, .symbol = "part_shown",
                               .numbers = asked->numbers, .number_count = PART_NUMBERS};
}

uint32_t dl_kit_copies_mapped(void) {
    char line[LINE_CAP];
    uint32_t found = 0;
    FILE *maps = fopen("/proc/self/maps", "re");
    if (maps == NULL) return UINT32_MAX;
    while (fgets(line, sizeof line, maps) != NULL) found += strstr(line, "/memfd:part") != NULL ? 1u : 0u;
    (void)fclose(maps);
    return found;
}

uint32_t dl_kit_descriptors(void) {
    uint32_t found = 0;
    DIR *folder = opendir("/proc/self/fd");
    if (folder == NULL) return 0;
    while (readdir(folder) != NULL) found++;
    (void)closedir(folder);
    return found;
}

void dl_kit_shut(int32_t file) { (void)close(file); }
