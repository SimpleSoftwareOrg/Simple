#include "lib/view/screendiff/tests/screendiff_kit.h"

#include <string.h>

enum { KIT_ARENA_BYTES = 1048576, KIT_TEXT_BYTES = 16384 };

typedef struct kit_title {
    const char *name;
    const char *key;
    const char *title;
} kit_title;

screendiff screendiff_kit_found;
static _Alignas(CORE_ARENA_MAX_ALIGN) unsigned char kit_arena[KIT_ARENA_BYTES];
static char kit_texts[2][KIT_TEXT_BYTES];
static char kit_out[KIT_TEXT_BYTES];

static core_str_t kit_title_of(void *context, const screendiff_name *wanted) {
    static const kit_title titles[] = {{"month", "", "The month"}, {"links", "", "Links"}, {"my_shifts", "", "Your shifts"}, {"my_shifts", "days", "Days"},
                                       {"money", "", "Money"}, {"nights", "", "Nights"}, {"post.approve", "", "Approve"}, {"post.stop", "", "Stop"}};
    if (context != NULL) return (core_str_t){0};
    for (size_t index = 0; index < sizeof titles / sizeof titles[0]; index++) {
        if (!core_str_eq(wanted->name, core_str_from_cstr(titles[index].name)) || !core_str_eq(wanted->key, core_str_from_cstr(titles[index].key))) continue;
        return core_str_from_cstr(titles[index].title);
    }
    return (core_str_t){0};
}

static core_str_t kit_quoted(core_buf_t *out) {
    char *text = kit_texts[0];
    core_str_t written = core_buf_str(out);
    if (written.ptr == kit_texts[1]) text = kit_texts[1];
    for (size_t index = 0; index < written.len; index++) {
        if (text[index] == '\'') text[index] = '"';
    }
    return written;
}

static const char *kit_run(const screendiff_ask *ask) {
    core_arena_t arena;
    core_buf_t out;
    CORE_ARENA_START(&arena, kit_arena);
    CORE_BUF_START(&out, kit_out);
    if (!screendiff_read(ask, &arena, &screendiff_kit_found)) return "not read";
    if (core_arena_used(&arena) != 0) return "room was left behind";
    screendiff_tell(&screendiff_kit_found, &out);
    return core_buf_overflow(&out) ? "too long" : core_buf_cstr(&out);
}

const char *screendiff_kit_told(bool page, const char *before, const char *after) {
    core_buf_t texts[2];
    CORE_BUF_START(&texts[0], kit_texts[0]);
    CORE_BUF_START(&texts[1], kit_texts[1]);
    core_buf_put_str(&texts[0], core_str_from_cstr(before));
    core_buf_put_str(&texts[1], core_str_from_cstr(after));
    const screendiff_ask ask = {.before = kit_quoted(&texts[0]), .after = kit_quoted(&texts[1]), .title = kit_title_of, .page = page};
    return kit_run(&ask);
}

static void kit_whole(core_buf_t *out, const screendiff_kit_whole *whole, const char *member) {
    core_buf_put_str(out, core_str_from_cstr(whole->head));
    core_buf_put_str(out, core_str_from_cstr(member));
    core_buf_put_str(out, core_str_from_cstr(whole->tail));
}

const char *screendiff_kit_member(const screendiff_kit_whole *whole, const char *before, const char *after) {
    core_buf_t texts[2];
    CORE_BUF_START(&texts[0], kit_texts[0]);
    CORE_BUF_START(&texts[1], kit_texts[1]);
    kit_whole(&texts[0], whole, before);
    kit_whole(&texts[1], whole, after);
    const screendiff_ask ask = {.before = kit_quoted(&texts[0]), .after = kit_quoted(&texts[1]), .title = kit_title_of, .page = whole->page};
    return kit_run(&ask);
}
