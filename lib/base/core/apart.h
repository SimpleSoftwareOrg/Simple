/* lib/base/core/apart.h: two ranges of memory that have no byte in common.
 *
 * core_apart(left, left_bytes, right, right_bytes): true when no byte belongs to both ranges. A range of 0 bytes
 * meets another one only strictly inside it.
 * The end of a range is never computed, so a length that would pass the end of the address space cannot wrap to a wrong answer.
 */
#ifndef LIB_BASE_CORE_APART_H
#define LIB_BASE_CORE_APART_H

#include <stdbool.h>
#include <stddef.h>

__attribute__((warn_unused_result)) static inline bool core_apart(const void *left, size_t left_bytes,
                                                                  const void *right, size_t right_bytes) {
    const unsigned char *first = left;
    const unsigned char *second = right;
    if (first <= second && (size_t)(second - first) >= left_bytes) return true;
    return first >= second && (size_t)(first - second) >= right_bytes;
}

#endif
