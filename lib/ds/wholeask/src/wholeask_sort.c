#include <stdint.h>

#include "lib/ds/wholeask/src/wholeask_internal.h"

enum { HEAP_ARITY = 2 };

static void sift(uint64_t *values, uint32_t root, uint32_t count) {
    uint64_t moved = values[root];
    uint32_t child = HEAP_ARITY * root + 1u;
    while (child < count) {
        if (child + 1u < count && values[child + 1u] > values[child]) child++;
        if (values[child] <= moved) break;
        values[root] = values[child];
        root = child;
        child = HEAP_ARITY * root + 1u;
    }
    values[root] = moved;
}

void wholeask_sort(uint64_t *values, uint32_t count) {
    for (uint32_t root = count / HEAP_ARITY; root > 0; root--) sift(values, root - 1u, count);
    for (uint32_t end = count; end > 1u; end--) {
        uint64_t largest = values[0];
        values[0] = values[end - 1u];
        values[end - 1u] = largest;
        sift(values, 0, end - 1u);
    }
}
