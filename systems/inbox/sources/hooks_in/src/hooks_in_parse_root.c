#include <string.h>

#include "systems/inbox/sources/hooks_in/src/hooks_in_internal.h"

static bool object_matches_product(const hooks_in_reader *reader, jpull_kind_t kind, uint8_t product) {
    core_str_t text;
    const char *expected = product == SOURCES_HOOK_PRODUCT_PAGE ? "page" : "instagram";
    if (!hooks_in_read_str(reader, kind, &text)) return false;
    return core_str_eq(text, core_str_from_cstr(expected));
}

static bool handle_root_key(const hooks_in_book *book, hooks_in_parse_work *work,
                            const jpull_tok_t *key, core_str_t body) {
    jpull_kind_t kind = hooks_in_next_tok(&work->reader);
    if (hooks_in_key_is(key, "object")) {
        if (!object_matches_product(&work->reader, kind, work->product)) return false;
        work->has_object = 1;
        return true;
    }
    if (hooks_in_key_is(key, "entry")) {
        if (kind != JP_BEGIN_ARR) return false;
        work->has_entry = 1;
        return hooks_in_parse_entry_array(book, work, body);
    }
    return hooks_in_skip_value(&work->reader, kind);
}

bool hooks_in_parse_body(const hooks_in_book *book, hooks_in_parse_work *work, core_str_t body) {
    if (!hooks_in_reader_open(&work->reader, body)) return false;
    if (hooks_in_next_tok(&work->reader) != JP_BEGIN_OBJ) return false;
    for (;;) {
        jpull_kind_t kind = hooks_in_next_tok(&work->reader);
        if (kind == JP_END_OBJ) break;
        if (kind != JP_KEY ||
            !hooks_in_save_key(&work->reader, work->tmp_key_outer, &work->tmp_tok_outer)) {
            return false;
        }
        if (!handle_root_key(book, work, &work->tmp_tok_outer, body)) return false;
    }
    if (hooks_in_next_tok(&work->reader) != JP_END) return false;
    return work->has_object != 0 && work->has_entry != 0;
}
