#ifndef _GNU_SOURCE
#define _GNU_SOURCE
#endif
#include <errno.h>
#include <inttypes.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/resource.h>
#include <sys/wait.h>
#include <unistd.h>

#include "ctest/ctest.h"
#include "lib/io/posix_dl/posix_dl.h"
#include "lib/io/posix_dl/tests/dl_kit.h"

enum {
    GAP_SHIFT = 32,
    BYTE4_MASK = 0xff,
    PRINT_FIRST = 0x20,
    PRINT_LAST = 0x7e,
    LINE_CAP = 256,
    EXCHANGES = 40,
    RLIMIT_BYTES = 1024 * 1024 * 1024,
    HEAP_BYTES = 64,
    ERR_CAP = 256,
    LOW_BYTES_MAX = 4
};

static const uintptr_t APART_GAP = (uintptr_t)1u << GAP_SHIFT;

#if defined(__SANITIZE_ADDRESS__)
static const bool is_sanitized = true;
#elif defined(__has_feature)
#if __has_feature(address_sanitizer)
static const bool is_sanitized = true;
#else
static const bool is_sanitized = false;
#endif
#else
static const bool is_sanitized = false;
#endif

static pdl_result opened(pdl_file *file, dl_kit_part part) {
    dl_kit_order asked;
    int32_t source = dl_kit_file(part);
    dl_kit_ask(&asked, source, part);
    pdl_result result = pdl_open(file, &asked.order);
    dl_kit_shut(source);
    return result;
}

static uintptr_t low_mask(uint32_t bytes) {
    return ((uintptr_t)1u << (bytes * 8u)) - 1u;
}

static uintptr_t fill_byte(uint32_t bytes, uint8_t value) {
    uintptr_t out = 0;
    for (uint32_t index = 0; index < bytes; index++) out |= (uintptr_t)value << (index * 8u);
    return out;
}

static bool letters_can_hit(uintptr_t base, pdl_span target, uint32_t low_bytes) {
    const uintptr_t kept = base & ~low_mask(low_bytes);
    const uintptr_t lo = kept | fill_byte(low_bytes, PRINT_FIRST);
    const uintptr_t hi = kept | fill_byte(low_bytes, PRINT_LAST);
    return lo < target.end && hi >= target.start;
}

static bool any_low_bytes_can_hit(uintptr_t base, pdl_span target, uint32_t low_bytes) {
    const uintptr_t kept = base & ~low_mask(low_bytes);
    const uintptr_t lo = kept;
    const uintptr_t hi = kept | low_mask(low_bytes);
    return lo < target.end && hi >= target.start;
}

static bool distance_apart(uintptr_t address, pdl_span span) {
    if (address >= span.start && address < span.end) return false;
    return address < span.start ? span.start - address >= APART_GAP : address - span.end >= APART_GAP;
}

static bool spans_apart(pdl_span left, pdl_span right) {
    if (left.end <= right.start) return right.start - left.end >= APART_GAP;
    if (right.end <= left.start) return left.start - right.end >= APART_GAP;
    return false;
}

static bool is_printable_byte4(uintptr_t address) {
    const uintptr_t byte4 = (address >> GAP_SHIFT) & BYTE4_MASK;
    return byte4 >= PRINT_FIRST && byte4 <= PRINT_LAST;
}

static uint32_t maps_lines(void) {
    static char line[LINE_CAP];
    uint32_t count = 0;
    FILE *maps = fopen("/proc/self/maps", "re");
    if (maps == NULL) return 0;
    while (fgets(line, sizeof line, maps) != NULL) count++;
    (void)fclose(maps);
    return count;
}

static uint64_t status_kib(const char *key) {
    static char line[LINE_CAP];
    uint64_t kib = 0;
    size_t key_len = strlen(key);
    FILE *status = fopen("/proc/self/status", "re");
    if (status == NULL) return 0;
    while (fgets(line, sizeof line, status) != NULL) {
        if (strncmp(line, key, key_len) == 0 && sscanf(line + key_len, " %" SCNu64 " kB", &kib) == 1) break;
    }
    (void)fclose(status);
    return kib;
}

static bool no_source_hits(const uintptr_t *sources, size_t count, pdl_span target) {
    for (size_t index = 0; index < count; index++) {
        if (!distance_apart(sources[index], target)) return false;
        for (uint32_t low = 1u; low <= LOW_BYTES_MAX; low++) {
            if (letters_can_hit(sources[index], target, low)) return false;
            if (any_low_bytes_can_hit(sources[index], target, low)) return false;
        }
    }
    return true;
}

static uintptr_t addr_of_ptr(const void *ptr) {
    uintptr_t addr = 0;
    memcpy(&addr, &ptr, sizeof addr);
    return addr;
}

static uintptr_t program_marker = 1;

static uintptr_t addr_of_fn(void (*fn)(ctest_t *)) {
    uintptr_t addr = 0;
    memcpy(&addr, &fn, sizeof addr);
    return addr;
}

static bool check_pair_apart(pdl_span old_span, pdl_span new_span, const uintptr_t *sources, size_t count) {
    if (!spans_apart(old_span, new_span)) return false;
    if (!no_source_hits(sources, count, old_span) || !no_source_hits(sources + 1, count - 1u, new_span)) return false;
    return !is_printable_byte4(old_span.start) && !is_printable_byte4(old_span.end - 1u) &&
           !is_printable_byte4(new_span.start) && !is_printable_byte4(new_span.end - 1u);
}

static void t_two_files_cannot_alias_through_low_bytes(ctest_t *test) {
    static pdl_file first;
    static pdl_file second;
    dl_kit_known known;
    pdl_span old_span;
    pdl_span new_span;
    void *heap = malloc(HEAP_BYTES);
    uintptr_t stack_local = 0;
    uintptr_t sources[6];
    CHECK(test, heap != NULL && dl_kit_know(&known));
    CHECK_EQ_U64(test, opened(&first, dl_kit_add()), PDL_OK);
    CHECK_EQ_U64(test, opened(&second, dl_kit_times()), PDL_OK);
    CHECK(test, pdl_range(&first, &old_span) && pdl_range(&second, &new_span));
    sources[0] = new_span.start;
    sources[1] = addr_of_ptr(known.function);
    sources[2] = addr_of_fn(t_two_files_cannot_alias_through_low_bytes);
    sources[3] = addr_of_ptr(&program_marker);
    sources[4] = addr_of_ptr(heap);
    sources[5] = addr_of_ptr(&stack_local);
    CHECK(test, check_pair_apart(old_span, new_span, sources, sizeof sources / sizeof sources[0]));
    CHECK_EQ_U64(test, pdl_close(&first), PDL_OK);
    CHECK_EQ_U64(test, pdl_close(&second), PDL_OK);
    CHECK(test, dl_kit_forget(&known));
    free(heap);
}

static uint32_t count_maps_token(const char *token) {
    static char line[LINE_CAP];
    uint32_t count = 0;
    FILE *maps = fopen("/proc/self/maps", "re");
    if (maps == NULL) return 0;
    while (fgets(line, sizeof line, maps) != NULL) {
        if (strstr(line, token) != NULL) count++;
    }
    (void)fclose(maps);
    return count;
}

static void t_forty_exchanges_keep_maps_list_small(ctest_t *test) {
    static pdl_file files[2];
    uint32_t lines_1 = 0;
    uint32_t lines_10 = 0;
    uint32_t lines_40 = 0;
    uint32_t guards_10 = 0;
    uint32_t guards_40 = 0;
    uint32_t memfd_10 = 0;
    uint32_t memfd_40 = 0;
    CHECK_EQ_U64(test, opened(&files[0], dl_kit_add()), PDL_OK);
    for (uint32_t turn = 1u; turn <= EXCHANGES; turn++) {
        uint32_t next = turn % 2u;
        uint32_t prev = 1u - next;
        CHECK_EQ_U64(test, opened(&files[next], next == 0 ? dl_kit_add() : dl_kit_times()), PDL_OK);
        CHECK_EQ_U64(test, pdl_close(&files[prev]), PDL_OK);
        if (turn == 1u) lines_1 = maps_lines();
        if (turn == 10u) {
            lines_10 = maps_lines();
            guards_10 = count_maps_token(" ---p ");
            memfd_10 = count_maps_token("/memfd:");
        }
        if (turn == EXCHANGES) {
            lines_40 = maps_lines();
            guards_40 = count_maps_token(" ---p ");
            memfd_40 = count_maps_token("/memfd:");
        }
    }
    CHECK_EQ_U64(test, pdl_close(&files[EXCHANGES % 2u]), PDL_OK);
    CHECK(test, lines_40 > 0 && guards_40 <= guards_10 + 2u && memfd_40 == memfd_10);
    CHECK(test, is_sanitized ? lines_40 <= lines_10 + EXCHANGES : lines_40 <= lines_1 + 16u);
}

static void run_rlimit_child(int32_t read_fd, int32_t write_fd) {
    uint64_t cap = status_kib("VmSize:") * 1024u + (uint64_t)RLIMIT_BYTES / 2u;
    struct rlimit limit = {.rlim_cur = cap, .rlim_max = cap};
    pdl_file file;
    (void)close(read_fd);
    if (dup2(write_fd, STDERR_FILENO) < 0) _exit(2);
    (void)close(write_fd);
    if (setrlimit(RLIMIT_AS, &limit) != 0) _exit(3);
    if (opened(&file, dl_kit_add()) != PDL_OK) _exit(4);
    _exit(pdl_close(&file) == PDL_OK ? 0 : 5);
}

static size_t read_err(int32_t fd, char *err_out, size_t err_cap) {
    size_t got = 0;
    while (got + 1u < err_cap) {
        ssize_t n = read(fd, err_out + got, err_cap - 1u - got);
        if (n <= 0) break;
        got += (size_t)n;
    }
    err_out[got] = '\0';
    return got;
}

__attribute__((noinline)) static int32_t rlimit_child(char *err_out, size_t err_cap) {
    int32_t pipe_fds[2] = {-1, -1};
    int32_t status = -1;
    pid_t child;
    if (pipe(pipe_fds) != 0) return -1;
    child = fork();
    if (child == 0) run_rlimit_child(pipe_fds[0], pipe_fds[1]);
    (void)close(pipe_fds[1]);
    if (read_err(pipe_fds[0], err_out, err_cap) == 0) err_out[0] = '\0';
    (void)close(pipe_fds[0]);
    if (child <= 0 || waitpid(child, &status, 0) != child || !WIFEXITED(status)) return -1;
    return WEXITSTATUS(status);
}

static void t_address_space_limit_loads_and_warns(ctest_t *test) {
    static char message[ERR_CAP];
    int32_t code = rlimit_child(message, sizeof message);
    CHECK_EQ_I64(test, code, 0);
    CHECK(test, strstr(message, "4 GiB apart") != NULL);
}

CTEST_SUITE("apart",
            {"two_files_cannot_alias_through_low_bytes", t_two_files_cannot_alias_through_low_bytes},
            {"forty_exchanges_keep_maps_list_small", t_forty_exchanges_keep_maps_list_small},
            {"address_space_limit_loads_and_warns", t_address_space_limit_loads_and_warns})
