#define _GNU_SOURCE
#include "lib/io/posix_dl/src/place.h"

#include <dlfcn.h>
#include <errno.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>
#include <sys/mman.h>
#include <unistd.h>

#include "lib/io/posix_dl/src/range.h"
#include "lib/io/posix_dl/src/sys.h"

enum {
    PLACE_TRIES = 16,
    STEP_SCALE = 2,
    BYTE4_SHIFT = 32,
    LOW40_SHIFT = 40,
    BYTE4_MASK = 0xff,
    BYTE4_FIRST_PRINT = 0x20,
    BYTE4_LAST_PRINT = 0x7e,
    GUARD_FLAGS = MAP_PRIVATE | MAP_ANONYMOUS | MAP_NORESERVE
};

static const uintptr_t APART_GAP = (uintptr_t)1u << BYTE4_SHIFT;
static const uintptr_t LOW40_MASK = ((uintptr_t)1u << LOW40_SHIFT) - 1u;

typedef struct pdl_slot {
    pdl_span guard_low;
    pdl_span hole;
    pdl_span guard_high;
    bool reserved;
} pdl_slot;

static void warn_line(const char *message) {
    ssize_t wrote = write(STDERR_FILENO, message, strlen(message));
    if (wrote < 0) errno = 0;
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
    if (span.start < span.end) pdl_sys_never_again(span);
}

static bool span_contains(pdl_span outer, pdl_span inner) {
    return inner.start >= outer.start && inner.end <= outer.end;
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

static bool guard_outside_hole(pdl_span place) {
    if (place.start < APART_GAP || UINTPTR_MAX - place.end < APART_GAP) return false;
    if (!map_guard_at(place.start - APART_GAP, APART_GAP)) return false;
    if (map_guard_at(place.end, APART_GAP)) return true;
    (void)munmap(ptr_of(place.start - APART_GAP), APART_GAP);
    return false;
}

static bool place_is_proven(const pdl_slot *slot, pdl_span place) {
    if (place.start >= place.end) return false;
    if (slot->reserved && span_contains(slot->hole, place)) return true;
    return guard_outside_hole(place);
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

static void set_slot(pdl_slot *slot, uintptr_t base, size_t need) {
    slot->guard_low = (pdl_span){base, base + APART_GAP};
    slot->hole = (pdl_span){base + APART_GAP, base + APART_GAP + need};
    slot->guard_high = (pdl_span){base + APART_GAP + need, base + APART_GAP + need + APART_GAP};
    slot->reserved = true;
}

static bool reserve_slot(size_t need, pdl_slot *slot) {
    const size_t total = APART_GAP + need + APART_GAP;
    void *raw;
    *slot = (pdl_slot){0};
    errno = 0;
    raw = mmap(NULL, total, PROT_NONE, GUARD_FLAGS, -1, 0);
    if (errno != 0) {
        warn_line(errno == ENOMEM ? "posix_dl: application file could not be placed 4 GiB apart: address space limit or no room\n"
                                  : "posix_dl: application file could not be placed 4 GiB apart: guard reservation failed\n");
        return false;
    }
    set_slot(slot, addr_of(raw), need);
    avoid_printable_byte4(slot, need);
    if (munmap(ptr_of(slot->hole.start), need) == 0) return true;
    warn_line("posix_dl: application file could not be placed 4 GiB apart: cannot open reserved slot\n");
    slot->reserved = false;
    return false;
}

static void finish_slot(const pdl_slot *slot, pdl_span place) {
    if (!slot->reserved) return;
    if (place.start >= place.end || !span_contains(slot->hole, place)) refill_span(slot->hole);
}

static void *keep_fallback(void *handle, const pdl_slot *slot, pdl_span place) {
    finish_slot(slot, place);
    warn_line("posix_dl: application file could not be placed 4 GiB apart: too close to another mapping\n");
    return handle;
}

static void fill_below(uintptr_t end, size_t max_bytes) {
    size_t filled = 0;
    size_t step = PDL_PAGE;
    while (step >= PDL_PAGE && filled < max_bytes) {
        if (step > max_bytes - filled || end - filled < step || !map_guard_at(end - filled - step, step)) {
            step /= STEP_SCALE;
            continue;
        }
        filled += step;
        if (step <= (max_bytes - filled) / STEP_SCALE) step *= STEP_SCALE;
    }
}

static void fill_above(uintptr_t start, size_t max_bytes) {
    size_t filled = 0;
    size_t step = PDL_PAGE;
    while (step >= PDL_PAGE && filled < max_bytes) {
        if (step > max_bytes - filled || UINTPTR_MAX - start - filled < step || !map_guard_at(start + filled, step)) {
            step /= STEP_SCALE;
            continue;
        }
        filled += step;
        if (step <= (max_bytes - filled) / STEP_SCALE) step *= STEP_SCALE;
    }
}

static void fill_rejected_hole(pdl_span place) {
    if (place.start >= place.end) return;
    refill_span(place);
    fill_below(place.start, APART_GAP);
    fill_above(place.end, APART_GAP);
}

static void *try_placed(int32_t copy, const char *path, const pdl_slot *slot) {
    for (uint32_t attempt = 0; attempt < PLACE_TRIES; attempt++) {
        pdl_span place = {0};
        void *handle = dlopen(path, RTLD_NOW | RTLD_LOCAL);
        if (handle == NULL) {
            refill_span(slot->hole);
            return NULL;
        }
        if (pdl_handle_range(handle, copy, true, &place) && place_is_proven(slot, place)) {
            finish_slot(slot, place);
            return handle;
        }
        if (attempt + 1u == PLACE_TRIES || dlclose(handle) != 0) return keep_fallback(handle, slot, place);
        fill_rejected_hole(place);
    }
    return NULL;
}

void *pdl_place_open(int32_t copy, const char *path) {
    pdl_span span;
    pdl_slot slot = {0};
    if (!pdl_copy_load_span(copy, true, &span)) {
        warn_line("posix_dl: application file could not be placed 4 GiB apart: cannot read file span\n");
        return dlopen(path, RTLD_NOW | RTLD_LOCAL);
    }
    if (!reserve_slot((size_t)(span.end - span.start), &slot)) return dlopen(path, RTLD_NOW | RTLD_LOCAL);
    return try_placed(copy, path, &slot);
}
