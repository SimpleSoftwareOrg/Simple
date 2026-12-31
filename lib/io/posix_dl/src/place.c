#define _GNU_SOURCE
#include "lib/io/posix_dl/src/place.h"

#include <dlfcn.h>
#include <elf.h>
#include <errno.h>
#include <fcntl.h>
#include <link.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>
#include <sys/mman.h>
#include <unistd.h>

#include "lib/io/posix_dl/posix_dl.h"
#include "lib/io/posix_dl/src/sys.h"

enum {
    PAGE = 4096,
    PLACE_TRIES = 16,
    BYTE4_SHIFT = 32,
    BYTE4_MASK = 0xff,
    BYTE4_FIRST_PRINT = 0x20,
    BYTE4_LAST_PRINT = 0x7e,
    LINE_CAP = 96,
    READ_CAP = 96,
    HEX_BASE = 16,
    DECIMAL_BASE = 10,
    RIGHTS_LEN = 4
};

static const uintptr_t APART_GAP = (uintptr_t)1u << BYTE4_SHIFT;
static const uintptr_t LOW40_MASK = ((uintptr_t)1u << 40) - 1u;
static const int GUARD_FLAGS = MAP_PRIVATE | MAP_ANONYMOUS | MAP_NORESERVE;

typedef struct pdl_slot {
    pdl_span guard_low;
    pdl_span hole;
    pdl_span guard_high;
    bool reserved;
} pdl_slot;

typedef struct line_reader {
    const char *text;
    size_t length;
    size_t at;
} line_reader;

typedef struct scan_state {
    pdl_span place;
    const pdl_slot *slot;
    pdl_span hole;
    char line[LINE_CAP];
    size_t used;
    bool apart;
} scan_state;

static void warn_line(const char *message) {
    size_t length = strlen(message);
    ssize_t wrote = write(STDERR_FILENO, message, length);
    if (wrote < 0) errno = 0;
}

static bool read_at(int32_t copy, uint64_t offset, void *into, size_t size) {
    if (offset > PDL_FILE_MAX) return false;
    return pread(copy, into, size, (off_t)offset) == (ssize_t)size;
}

static void widen_span(pdl_span *span, uintptr_t start, uintptr_t end) {
    if (start < span->start) span->start = start;
    if (end > span->end) span->end = end;
}

__attribute__((noinline)) static bool load_span(int32_t copy, pdl_span *span, bool round_pages) {
    Elf64_Ehdr head;
    *span = (pdl_span){.start = UINTPTR_MAX};
    if (!read_at(copy, 0, &head, sizeof head)) return false;
    for (uint32_t index = 0; index < head.e_phnum; index++) {
        Elf64_Phdr part;
        uintptr_t low;
        uintptr_t high;
        if (!read_at(copy, head.e_phoff + (uint64_t)index * sizeof part, &part, sizeof part)) return false;
        if (part.p_type != PT_LOAD) continue;
        low = round_pages ? part.p_vaddr / PAGE * PAGE : part.p_vaddr;
        high = part.p_vaddr + part.p_memsz;
        if (round_pages) high = (high + PAGE - 1u) / PAGE * PAGE;
        widen_span(span, low, high);
    }
    return span->start < span->end;
}

static bool span_length(int32_t copy, size_t *length) {
    pdl_span span;
    if (!load_span(copy, &span, true)) return false;
    *length = (size_t)(span.end - span.start);
    return *length > 0;
}

static bool range_of_handle(void *handle, int32_t copy, pdl_span *place) {
    struct link_map *own = NULL;
    pdl_span found;
    if (handle == NULL || dlinfo(handle, RTLD_DI_LINKMAP, &own) != 0 || own == NULL) return false;
    if (!load_span(copy, &found, false)) return false;
    *place = (pdl_span){own->l_addr + found.start, own->l_addr + found.end};
    return true;
}

static void *ptr_of(uintptr_t address) {
    void *ptr = NULL;
    memcpy(&ptr, &address, sizeof ptr);
    return ptr;
}

static uintptr_t addr_of(const void *ptr) {
    uintptr_t address = 0;
    memcpy(&address, &ptr, sizeof address);
    return address;
}

static bool is_printable_byte4(uintptr_t address) {
    const uintptr_t byte4 = (address >> BYTE4_SHIFT) & BYTE4_MASK;
    return byte4 >= BYTE4_FIRST_PRINT && byte4 <= BYTE4_LAST_PRINT;
}

static bool has_printable_byte4(pdl_span span) {
    return span.start < span.end && (is_printable_byte4(span.start) || is_printable_byte4(span.end - 1u));
}

static void refill_span(pdl_span span) {
    if (span.start >= span.end) return;
    pdl_sys_never_again(span);
}

static bool map_guard_at(uintptr_t start, size_t bytes) {
    void *wanted = ptr_of(start);
    void *got;
    errno = 0;
    got = mmap(wanted, bytes, PROT_NONE, GUARD_FLAGS | MAP_FIXED_NOREPLACE, -1, 0);
    if (errno != 0) return false;
    if (got != wanted) {
        (void)munmap(got, bytes);
        return false;
    }
    return true;
}

static void avoid_printable_byte4(pdl_slot *slot, size_t need) {
    uintptr_t target_end;
    uintptr_t target_start;
    if (!has_printable_byte4(slot->hole)) return;
    target_end = (slot->hole.start & ~LOW40_MASK) | ((uintptr_t)BYTE4_FIRST_PRINT << BYTE4_SHIFT);
    if (target_end <= need + APART_GAP) return;
    target_start = target_end - need - APART_GAP;
    if (target_start >= slot->guard_low.start) return;
    if (!map_guard_at(target_start, (size_t)(slot->guard_low.start - target_start))) return;
    slot->guard_low = (pdl_span){target_start, target_end - need};
    slot->hole = (pdl_span){target_end - need, target_end};
    slot->guard_high = (pdl_span){target_end, target_end + APART_GAP};
}

static bool reserve_slot(size_t need, pdl_slot *slot) {
    const size_t total = APART_GAP + need + APART_GAP;
    uintptr_t base;
    void *raw;
    *slot = (pdl_slot){0};
    errno = 0;
    raw = mmap(NULL, total, PROT_NONE, GUARD_FLAGS, -1, 0);
    if (errno != 0) {
        warn_line(errno == ENOMEM ? "posix_dl: application file could not be placed 4 GiB apart: address space limit or no room\n"
                                  : "posix_dl: application file could not be placed 4 GiB apart: guard reservation failed\n");
        return false;
    }
    base = addr_of(raw);
    slot->guard_low = (pdl_span){base, base + APART_GAP};
    slot->hole = (pdl_span){base + APART_GAP, base + APART_GAP + need};
    slot->guard_high = (pdl_span){base + APART_GAP + need, base + total};
    slot->reserved = true;
    avoid_printable_byte4(slot, need);
    if (munmap(ptr_of(slot->hole.start), need) != 0) {
        warn_line("posix_dl: application file could not be placed 4 GiB apart: cannot open reserved slot\n");
        slot->reserved = false;
        return false;
    }
    return true;
}

static uint32_t hex_digit(unsigned char ch) {
    if (ch >= '0' && ch <= '9') return (uint32_t)(ch - '0');
    return ch >= 'a' && ch <= 'f' ? (uint32_t)(ch - 'a') + DECIMAL_BASE : HEX_BASE;
}

static bool take_hex(line_reader *now, char after, uintptr_t *value) {
    size_t begun = now->at;
    *value = 0;
    while (now->at < now->length && hex_digit((unsigned char)now->text[now->at]) < HEX_BASE) {
        *value = *value * HEX_BASE + hex_digit((unsigned char)now->text[now->at]);
        now->at++;
    }
    if (now->at == begun || now->at == now->length || now->text[now->at] != after) return false;
    now->at++;
    return true;
}

static bool skip_token(line_reader *now) {
    size_t begun = now->at;
    while (now->at < now->length && now->text[now->at] != ' ') now->at++;
    if (now->at == begun || now->at == now->length) return false;
    now->at++;
    return true;
}

static bool is_none_rights(const line_reader *now) {
    if (now->length - now->at < RIGHTS_LEN + 1u) return false;
    return memcmp(now->text + now->at, "---", 3u) == 0 && now->text[now->at + RIGHTS_LEN] == ' ';
}

static bool is_zero_inode(line_reader now) {
    return now.at < now.length && now.text[now.at] == '0' && (now.at + 1u == now.length || now.text[now.at + 1u] == ' ');
}

static bool is_anon_none(line_reader now) {
    size_t dev_start;
    if (!is_none_rights(&now)) return false;
    now.at += RIGHTS_LEN + 1u;
    if (!skip_token(&now)) return false;
    dev_start = now.at;
    if (!skip_token(&now) || now.at - dev_start != 6u || memcmp(now.text + dev_start, "00:00", 5u) != 0) return false;
    return is_zero_inode(now);
}

static bool spans_overlap(pdl_span left, pdl_span right) {
    return left.start < right.end && right.start < left.end;
}

static bool span_contains(pdl_span outer, pdl_span inner) {
    return inner.start >= outer.start && inner.end <= outer.end;
}

static bool piece_apart(pdl_span place, pdl_span piece) {
    if (piece.end <= place.start) return place.start - piece.end >= APART_GAP;
    if (piece.start >= place.end) return piece.start - place.end >= APART_GAP;
    return false;
}

static void subtract_guard(pdl_span part, pdl_span guard, pdl_span *out, uint32_t *count) {
    if (!spans_overlap(part, guard)) {
        out[(*count)++] = part;
        return;
    }
    if (part.start < guard.start) out[(*count)++] = (pdl_span){part.start, guard.start};
    if (part.end > guard.end) out[(*count)++] = (pdl_span){guard.end, part.end};
}

static bool anon_apart(pdl_span place, pdl_span map, const pdl_slot *slot) {
    pdl_span mid[2];
    pdl_span rest[4];
    uint32_t mid_count = 0;
    uint32_t rest_count = 0;
    if (!slot->reserved) return piece_apart(place, map);
    subtract_guard(map, slot->guard_low, mid, &mid_count);
    for (uint32_t index = 0; index < mid_count; index++) subtract_guard(mid[index], slot->guard_high, rest, &rest_count);
    for (uint32_t index = 0; index < rest_count; index++) {
        if (!piece_apart(place, rest[index])) return false;
    }
    return true;
}

static void note_neighbor(scan_state *state, pdl_span map) {
    if (map.end <= state->place.start && map.end > state->hole.start) state->hole.start = map.end;
    if (map.start >= state->place.end && map.start < state->hole.end) state->hole.end = map.start;
}

static bool line_apart(scan_state *state) {
    line_reader now = {.text = state->line, .length = state->used, .at = 0};
    pdl_span map;
    if (!take_hex(&now, '-', &map.start) || !take_hex(&now, ' ', &map.end) || map.start >= map.end) return false;
    if (spans_overlap(map, state->place)) return true;
    note_neighbor(state, map);
    return is_anon_none(now) ? anon_apart(state->place, map, state->slot) : piece_apart(state->place, map);
}

static void feed_bytes(scan_state *state, const char *buf, size_t got) {
    for (size_t index = 0; index < got; index++) {
        if (buf[index] == '\n') {
            if (!line_apart(state)) state->apart = false;
            state->used = 0;
            continue;
        }
        if (state->used < sizeof state->line) state->line[state->used++] = buf[index];
    }
}

__attribute__((noinline)) static bool is_apart(pdl_span place, const pdl_slot *slot, pdl_span *hole) {
    scan_state state = {.place = place, .slot = slot, .hole = {0, UINTPTR_MAX}, .apart = true};
    char buf[READ_CAP];
    int fd = open("/proc/self/maps", O_RDONLY | O_CLOEXEC);
    ssize_t got = 1;
    if (fd < 0) return false;
    while (got > 0) {
        got = read(fd, buf, sizeof buf);
        if (got > 0) feed_bytes(&state, buf, (size_t)got);
    }
    (void)close(fd);
    *hole = state.hole;
    return got == 0 && state.used == 0 && state.apart;
}

static void fill_rejected_hole(pdl_span place, pdl_span hole) {
    uintptr_t lo = (hole.start + PAGE - 1u) / PAGE * PAGE;
    uintptr_t hi = hole.end / PAGE * PAGE;
    if (lo < hi && hi - lo <= 2u * APART_GAP && lo <= place.start && hi >= place.end) {
        pdl_sys_never_again((pdl_span){lo, hi});
        return;
    }
    if (place.start < place.end) pdl_sys_never_again(place);
}

static void finish_slot(const pdl_slot *slot, pdl_span place) {
    if (!slot->reserved) return;
    if (place.start >= place.end || !span_contains(slot->hole, place)) refill_span(slot->hole);
}

static void *keep_fallback(void *handle, const pdl_slot *slot, pdl_span place, const char *why) {
    finish_slot(slot, place);
    warn_line(why);
    return handle;
}

__attribute__((noinline)) static void *try_placed(int32_t copy, const char *path, const pdl_slot *slot) {
    for (uint32_t attempt = 0; attempt < PLACE_TRIES; attempt++) {
        pdl_span place = {0};
        pdl_span hole = {0};
        void *handle = dlopen(path, RTLD_NOW | RTLD_LOCAL);
        if (handle == NULL) {
            refill_span(slot->hole);
            return NULL;
        }
        if (range_of_handle(handle, copy, &place) && is_apart(place, slot, &hole)) {
            finish_slot(slot, place);
            return handle;
        }
        if (attempt + 1u == PLACE_TRIES || dlclose(handle) != 0) {
            return keep_fallback(handle, slot, place, "posix_dl: application file could not be placed 4 GiB apart: too close to another mapping\n");
        }
        fill_rejected_hole(place, hole);
    }
    return NULL;
}

void *pdl_place_open(int32_t copy, const char *path) {
    size_t need = 0;
    pdl_slot slot = {0};
    if (!span_length(copy, &need)) {
        warn_line("posix_dl: application file could not be placed 4 GiB apart: cannot read file span\n");
        return dlopen(path, RTLD_NOW | RTLD_LOCAL);
    }
    if (!reserve_slot(need, &slot)) return dlopen(path, RTLD_NOW | RTLD_LOCAL);
    return try_placed(copy, path, &slot);
}
