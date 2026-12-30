#include "lib/base/core/bytes.h"
#include "systems/factory_work/run/disk_book/src/disk_book_internal.h"

enum { DISK_BOOK_DIVIDED_BITS = 64, DISK_BOOK_TOP_BIT = DISK_BOOK_DIVIDED_BITS - 1 };

disk_book_u128 disk_book_mul128(uint64_t left, uint64_t right) {
    uint64_t left_low = left & UINT32_MAX;
    uint64_t left_high = left >> CORE_BITS_OF_32;
    uint64_t right_low = right & UINT32_MAX;
    uint64_t right_high = right >> CORE_BITS_OF_32;
    uint64_t prod_ll = left_low * right_low;
    uint64_t prod_lh = left_low * right_high;
    uint64_t prod_hl = left_high * right_low;
    uint64_t prod_hh = left_high * right_high;
    uint64_t mid = (prod_ll >> CORE_BITS_OF_32) + (prod_lh & UINT32_MAX) + (prod_hl & UINT32_MAX);
    disk_book_u128 out;
    out.high = prod_hh + (prod_lh >> CORE_BITS_OF_32) + (prod_hl >> CORE_BITS_OF_32) + (mid >> CORE_BITS_OF_32);
    out.low = (mid << CORE_BITS_OF_32) | (prod_ll & UINT32_MAX);
    return out;
}

uint64_t disk_book_div128(uint64_t high, uint64_t low, uint64_t den) {
    uint64_t quot = 0u;
    uint64_t rem = high;
    uint32_t bit;
    for (bit = 0u; bit < DISK_BOOK_DIVIDED_BITS; bit++) {
        uint64_t carry = rem >> DISK_BOOK_TOP_BIT;
        rem = (rem << 1u) | (low >> DISK_BOOK_TOP_BIT);
        low <<= 1u;
        quot <<= 1u;
        if (carry != 0u || rem >= den) {
            rem -= den;
            quot |= 1u;
        }
    }
    return quot;
}

uint64_t disk_book_mul_div(uint64_t first, uint64_t second, uint64_t den_a, uint64_t den_b) {
    disk_book_u128 prod = disk_book_mul128(first, second);
    uint64_t quot_high = prod.high / den_a;
    uint64_t quot_low = disk_book_div128(prod.high % den_a, prod.low, den_a);
    if (quot_high >= den_b) {
        return UINT64_MAX;
    }
    return disk_book_div128(quot_high, quot_low, den_b);
}

bool disk_book_u128_le(disk_book_u128 left, disk_book_u128 right) {
    if (left.high != right.high) {
        return left.high < right.high;
    }
    return left.low <= right.low;
}

static bool disk_book_fall_within(const disk_book_root *root, uint64_t free_bytes, int64_t now_us, uint64_t limit_us) {
    uint64_t elapsed;
    disk_book_u128 left;
    disk_book_u128 right;
    if (!disk_book_root_active(root) || root->floor == 0u) {
        return false;
    }
    elapsed = disk_book_age_us(now_us, root->mark_us);
    if (elapsed < DISK_BOOK_MIN_FALL_US || free_bytes >= root->mark_free) {
        return false;
    }
    if (free_bytes <= root->floor) {
        return true;
    }
    left = disk_book_mul128(free_bytes - root->floor, elapsed);
    right = disk_book_mul128(root->mark_free - free_bytes, limit_us);
    return disk_book_u128_le(left, right);
}

bool disk_book_left_s(const disk_book_root *root, uint64_t free_bytes, int64_t now_us, uint64_t *left_out) {
    uint64_t elapsed;
    if (left_out != NULL) {
        *left_out = 0u;
    }
    if (!disk_book_root_active(root) || root->floor == 0u || left_out == NULL) {
        return false;
    }
    elapsed = disk_book_age_us(now_us, root->mark_us);
    if (elapsed < DISK_BOOK_MIN_FALL_US || free_bytes >= root->mark_free) {
        return false;
    }
    if (free_bytes <= root->floor) {
        return true;
    }
    *left_out = disk_book_mul_div(free_bytes - root->floor, elapsed, DISK_BOOK_SECOND_US, root->mark_free - free_bytes);
    return true;
}

static uint8_t disk_book_hold_or_clear(const disk_book_root *root, uint64_t free_bytes, int64_t now_us, uint8_t prev) {
    uint64_t warn = disk_book_sat_add(root->floor, root->floor / DISK_BOOK_QUARTER_DIV);
    uint64_t clear = disk_book_sat_add(warn, DISK_BOOK_FREE_MOVE_BYTES);
    uint64_t floor_clear = disk_book_sat_add(root->floor, DISK_BOOK_FREE_MOVE_BYTES);
    if (prev == RUN_DISK_ENOUGH) {
        return RUN_DISK_ENOUGH;
    }
    if (free_bytes >= clear && !disk_book_fall_within(root, free_bytes, now_us, DISK_BOOK_CLEAR_FALL_US)) {
        return RUN_DISK_ENOUGH;
    }
    if (prev == RUN_DISK_BELOW && free_bytes < floor_clear) {
        return RUN_DISK_BELOW;
    }
    return RUN_DISK_WARNING;
}

static uint8_t disk_book_below_or_warn(const disk_book_root *root, uint64_t free_bytes, int64_t now_us, uint8_t prev) {
    uint64_t warn = disk_book_sat_add(root->floor, root->floor / DISK_BOOK_QUARTER_DIV);
    if (prev == RUN_DISK_BELOW && free_bytes < disk_book_sat_add(root->floor, DISK_BOOK_FREE_MOVE_BYTES)) {
        return RUN_DISK_BELOW;
    }
    if (free_bytes < warn || disk_book_fall_within(root, free_bytes, now_us, DISK_BOOK_HOUR_US)) {
        return RUN_DISK_WARNING;
    }
    return disk_book_hold_or_clear(root, free_bytes, now_us, prev);
}

uint8_t disk_book_level(const disk_book_root *root, uint64_t free_bytes, uint8_t state, int64_t now_us) {
    uint8_t prev;
    if (root == NULL || root->floor == 0u) {
        return RUN_DISK_ENOUGH;
    }
    if (state == RUN_DISK_STATE_UNREADABLE) {
        return root->level;
    }
    if (free_bytes < root->floor) {
        return RUN_DISK_BELOW;
    }
    prev = disk_book_root_active(root) ? root->level : RUN_DISK_ENOUGH;
    return disk_book_below_or_warn(root, free_bytes, now_us, prev);
}
