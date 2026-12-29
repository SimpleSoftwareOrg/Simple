#include "lib/view/screendoc/src/screendoc_internal.h"

enum { COUNTED_WAITING_MAX = 40, COUNTED_NUMBER_LETTERS = 24 };

typedef struct counted_work {
    const json_value_t *waiting[COUNTED_WAITING_MAX];
    const json_value_t *row;
    size_t count;
    size_t longest;
    size_t values;
} counted_work;

static void counted_wait(counted_work *work, const json_value_t *value) {
    core_str_t text = screendoc_text(value);
    if (text.len > work->longest) work->longest = text.len;
    if (json_type(value) != JSON_OBJECT && json_type(value) != JSON_ARRAY) return;
    if (work->count == COUNTED_WAITING_MAX) return;
    work->waiting[work->count] = value;
    work->count++;
}

static void counted_open(counted_work *work, const json_value_t *value) {
    core_str_t path = screendoc_text(screendoc_get(value, "@path"));
    if (path.ptr != NULL) {
        work->values += screendoc_value_words(work->row, path).len;
        return;
    }
    const json_value_t *args = screendoc_get(value, "args");
    if (args != NULL && screendoc_get(args, "value") != NULL) work->values += COUNTED_NUMBER_LETTERS;
    const json_value_t *members = args != NULL ? args : value;
    for (size_t index = 0; index < json_len(members); index++) counted_wait(work, json_at(members, index));
}

size_t screendoc_call_letters(const json_value_t *call, const json_value_t *row) {
    counted_work work = {.row = row, .count = 1};
    work.waiting[0] = call;
    while (work.count > 0) {
        work.count--;
        counted_open(&work, work.waiting[work.count]);
    }
    return work.longest + work.values;
}
