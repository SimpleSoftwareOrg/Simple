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

void *dl_kit_program(void) { return dlopen(NULL, RTLD_NOW); }

void *dl_kit_libc(void) { return dlopen("libc.so.6", RTLD_NOW | RTLD_NOLOAD); }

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

uint32_t dl_kit_mappings(void) {
    uint32_t lines = 0;
    FILE *maps = fopen("/proc/self/maps", "re");
    if (maps == NULL) return 0;
    for (int letter = fgetc(maps); letter != EOF; letter = fgetc(maps)) lines += letter == '\n' ? 1u : 0u;
    (void)fclose(maps);
    return lines;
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
