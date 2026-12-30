#include "lib/base/core/narrow.h"
#include "lib/ds/shwrite/src/shwrite_internal.h"

void shwrite_learn(shwrite_search *search, uint32_t *steps) {
    core_str_t old = search->old;
    size_t same = 0;
    steps[0] = 0;
    for (size_t pos = 1; pos < old.len; pos++) {
        while (same > 0 && old.ptr[pos] != old.ptr[same]) same = steps[same - 1u];
        if (old.ptr[pos] == old.ptr[same]) same++;
        steps[pos] = core_at_most_u32(same, UINT32_MAX);
    }
    search->steps = steps;
}

bool shwrite_next(shwrite_search *search, size_t *place) {
    core_str_t old = search->old;
    while (search->place < search->text.len) {
        char byte = search->text.ptr[search->place];
        while (search->same > 0 && byte != old.ptr[search->same]) search->same = search->steps[search->same - 1u];
        if (byte == old.ptr[search->same]) search->same++;
        search->place++;
        if (search->same != old.len) continue;
        *place = search->place - old.len;
        search->same = search->steps[old.len - 1u];
        return true;
    }
    return false;
}

size_t shwrite_count_lines(core_str_t text, size_t limit) {
    size_t count = 1;
    for (size_t pos = 0; pos < limit && pos < text.len; pos++) {
        if (text.ptr[pos] == '\n') count++;
    }
    return count;
}
