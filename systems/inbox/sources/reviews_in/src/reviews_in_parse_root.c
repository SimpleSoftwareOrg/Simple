#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "systems/inbox/sources/reviews_in/src/reviews_in_internal.h"

bool reviews_in_parse_handle_root_key(reviews_in_parse_work *work, const jpull_tok_t *key, core_str_t body) {
    jpull_kind_t kind = reviews_in_next_tok(&work->reader);
    if (reviews_in_key_is(key, "reviews")) {
        if (kind != JP_BEGIN_ARR) return false;
        work->sum.has_reviews = 1;
        return reviews_in_parse_reviews_array(work, body);
    }
    if (reviews_in_key_is(key, "error")) {
        if (kind != JP_BEGIN_OBJ) return false;
        work->sum.has_error = 1;
        return reviews_in_parse_error_obj(work);
    }
    return reviews_in_parse_root_scalar(work, key, kind);
}

bool reviews_in_parse_envelope(reviews_in_parse_work *work, core_str_t body) {
    if (!reviews_in_reader_open(&work->reader, body)) return false;
    if (reviews_in_next_tok(&work->reader) != JP_BEGIN_OBJ) return false;
    for (;;) {
        jpull_kind_t kind = reviews_in_next_tok(&work->reader);
        if (kind == JP_END_OBJ) break;
        if (kind != JP_KEY || !reviews_in_save_key(&work->reader, work->key_room, &work->key_tok)) return false;
        if (!reviews_in_parse_handle_root_key(work, &work->key_tok, body)) return false;
    }
    return reviews_in_next_tok(&work->reader) == JP_END;
}
