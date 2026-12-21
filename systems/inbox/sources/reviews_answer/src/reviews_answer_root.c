#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "systems/inbox/sources/reviews_answer/reviews_answer.h"

bool reviews_answer_parse_handle_root_key(reviews_answer_work *work, const jpull_tok_t *key, core_str_t body) {
    jpull_kind_t kind = reviews_answer_next_tok(&work->reader);
    if (reviews_answer_key_is(key, "reviews")) {
        if (kind != JP_BEGIN_ARR) return false;
        work->sum.has_reviews = 1;
        return reviews_answer_parse_reviews_array(work, body);
    }
    if (reviews_answer_key_is(key, "error")) {
        if (kind != JP_BEGIN_OBJ) return false;
        work->sum.has_error = 1;
        return reviews_answer_parse_error_obj(work);
    }
    return reviews_answer_parse_root_scalar(work, key, kind);
}

bool reviews_answer_parse_envelope(reviews_answer_work *work, core_str_t body, reviews_answer_sink sink,
                                   void *context) {
    work->sink = sink;
    work->sink_context = context;
    if (!reviews_answer_reader_open(&work->reader, body)) return false;
    if (reviews_answer_next_tok(&work->reader) != JP_BEGIN_OBJ) return false;
    for (;;) {
        jpull_kind_t kind = reviews_answer_next_tok(&work->reader);
        if (kind == JP_END_OBJ) break;
        if (kind != JP_KEY || !reviews_answer_save_key(&work->reader, work->key_room, &work->key_tok)) {
            return false;
        }
        if (!reviews_answer_parse_handle_root_key(work, &work->key_tok, body)) return false;
    }
    return reviews_answer_next_tok(&work->reader) == JP_END;
}
