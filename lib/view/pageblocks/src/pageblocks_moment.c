#include <string.h>

#include "lib/fmt/sha256/sha256.h"
#include "lib/view/pageblocks/moment/pageblocks_moment.h"
#include "lib/view/pageblocks/src/pageblocks_internal.h"

_Static_assert((int)PAGEBLOCKS_MARK_BYTES == (int)SHA256_BYTES, "a mark of a recorded look is a whole sum");

pageblocks_time pageblocks_moment_take(pageblocks *look, bool planned) {
    pageblocks_moment now = {0};
    pageblocks_own *own = &look->own;
    if (!own->asks.ops->now(own->asks.context, &own->ask, &now)) return PAGEBLOCKS_TIME_OVER;
    bool rights = !planned || pageblocks_same_person(&own->moment.person, own->moment.now_s, &now.person, now.now_s);
    bool same = rights && (!planned || now.store == own->moment.store || own->anew >= PAGEBLOCKS_ANEW);
    own->moment = now;
    own->asking.now_s = now.now_s;
    return same ? PAGEBLOCKS_TIME_SAME : PAGEBLOCKS_TIME_CHANGED;
}

bool pageblocks_own_change(pageblocks *look) {
    pageblocks_moment after = {0};
    pageblocks_own *own = &look->own;
    if (!own->asks.ops->now(own->asks.context, &own->ask, &after)) return false;
    own->moment.store = after.store;
    return true;
}

static bool moment_mark(pageblocks *look, const pageblocks_source *source, uint8_t mark[PAGEBLOCKS_MARK_BYTES]) {
    core_buf_t text;
    const core_str_t parts[] = {core_str_from_cstr(source->look->read), source->only, source->after, core_str_from_cstr(look->asked)};
    if (!core_buf_init(&text, look->other, sizeof look->other)) return false;
    for (size_t index = 0; index < sizeof parts / sizeof parts[0]; index++) {
        core_buf_put_str(&text, parts[index]);
        core_buf_put_char(&text, '\n');
    }
    core_str_t whole = core_buf_str(&text);
    return !core_buf_overflow(&text) && sha256_of(whole.ptr, whole.len, mark);
}

static bool moment_opened(const pageblocks_own *own, const uint8_t mark[PAGEBLOCKS_MARK_BYTES]) {
    for (uint32_t index = 0; index < own->opened_count; index++) {
        if (memcmp(own->opened[index], mark, PAGEBLOCKS_MARK_BYTES) == 0) return true;
    }
    return false;
}

bool pageblocks_record(pageblocks *look, const pageblocks_source *source) {
    uint8_t mark[PAGEBLOCKS_MARK_BYTES];
    pageblocks_own *own = &look->own;
    if (own->asks.ops == NULL || own->asks.ops->opened == NULL) return false;
    bool marked = moment_mark(look, source, mark);
    if (marked && moment_opened(own, mark)) return true;
    if (!own->asks.ops->opened(own->asks.context, &own->ask, source)) return false;
    if (!pageblocks_own_change(look)) return false;
    if (!marked || own->opened_count == PAGEBLOCKS_SOURCES) return true;
    memcpy(own->opened[own->opened_count], mark, sizeof mark);
    own->opened_count++;
    return true;
}
