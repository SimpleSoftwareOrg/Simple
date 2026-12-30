#include "lib/view/screendiff/src/screendiff_internal.h"

enum { WHEN_MOST = 72 };

typedef struct when_sort {
    const char *call;
    const char *agreed;
    const char *denied;
    bool alone;
    uint8_t reserved[7];
} when_sort;

typedef struct when_told {
    core_str_t path;
    const char *words;
    const json_value_t *limit;
} when_told;

static const when_sort when_sorts[] = {{.call = "required", .agreed = " is known", .denied = " is not known", .alone = true},
                                       {.call = "juiKnown", .agreed = " is known", .denied = " is not known", .alone = true},
                                       {.call = "juiEqual", .agreed = " is ", .denied = " is not "},
                                       {.call = "juiGreater", .agreed = " is more than ", .denied = " is not more than "},
                                       {.call = "juiLess", .agreed = " is less than ", .denied = " is not less than "},
                                       {.call = "juiAtMost", .agreed = " is at most ", .denied = " is not at most "},
                                       {.call = "juiAtLeast", .agreed = " is at least ", .denied = " is not at least "}};

static bool when_calls(const json_value_t *value, const char *call) {
    return core_str_eq(diff_text(value, "@call"), core_str_from_cstr(call));
}

static const json_value_t *when_denied(const json_value_t *value) {
    const json_value_t *args = diff_get(value, "args");
    const json_value_t *first = diff_get(args, "a");
    bool flag = true;
    if (when_calls(value, "not")) return diff_get(args, "value");
    if (!when_calls(value, "juiEqual") || diff_text(first, "@call").len == 0) return NULL;
    return json_get_bool(diff_get(args, "b"), &flag) && !flag ? first : NULL;
}

static when_told when_of(const json_value_t *value, bool denied) {
    const json_value_t *args = diff_get(value, "args");
    when_told told = {.path = diff_text(value, "@path"), .words = denied ? " is no" : " is yes"};
    for (uint32_t index = 0; index < sizeof when_sorts / sizeof when_sorts[0]; index++) {
        const when_sort *sort = &when_sorts[index];
        if (!when_calls(value, sort->call)) continue;
        told = (when_told){.path = diff_text(diff_get(args, sort->alone ? "value" : "a"), "@path"), .words = denied ? sort->denied : sort->agreed};
        if (sort->alone) return told;
        told.limit = diff_get(args, "b");
        if (told.limit == NULL || json_type(told.limit) == JSON_OBJECT || json_type(told.limit) == JSON_ARRAY) told.path = (core_str_t){0};
        return told;
    }
    return told;
}

static void when_limit(diff_work *work, core_buf_t *out, const json_value_t *limit) {
    const char *quote = json_type(limit) == JSON_STRING ? "\"" : "";
    core_str_t words = diff_value(work, limit);
    core_buf_put_str(out, core_str_from_cstr(quote));
    core_buf_put_str(out, quote[0] == '\0' ? words : diff_spaced(work, words));
    core_buf_put_str(out, core_str_from_cstr(quote));
}

core_str_t diff_when(diff_work *work, const json_value_t *condition) {
    const json_value_t *inner = when_denied(condition);
    bool denied = false;
    core_buf_t out;
    for (uint32_t depth = 0; inner != NULL && depth < JSON_MAX_DEPTH; depth++) {
        condition = inner;
        denied = !denied;
        inner = when_denied(condition);
    }
    const when_told told = when_of(condition, denied);
    if (told.path.len == 0 || !diff_room(work, &out)) return (core_str_t){0};
    core_buf_put_char(&out, '"');
    core_buf_put_str(&out, diff_spaced(work, told.path));
    core_buf_put_char(&out, '"');
    core_buf_put_str(&out, core_str_from_cstr(told.words));
    if (told.limit != NULL) when_limit(work, &out, told.limit);
    return core_buf_overflow(&out) || core_buf_len(&out) > WHEN_MOST ? (core_str_t){0} : core_buf_str(&out);
}
