#include "lib/fmt/desksite/src/desksite_internal.h"

enum { DESKSITE_QUOTES = sizeof "\"\"" - 1 };

static bool desksite_step_over(core_str_t *rest, size_t used) {
    if (used == rest->len) {
        *rest = (core_str_t){NULL, 0};
        return true;
    }
    if (rest->ptr[used] != ' ' || used + 1u == rest->len || rest->ptr[used + 1u] == ' ') {
        return false;
    }
    *rest = (core_str_t){rest->ptr + used + 1u, rest->len - used - 1u};
    return true;
}

bool desksite_take_word(core_str_t *rest, core_str_t *word) {
    size_t used = 0;
    if (rest->ptr == NULL) {
        return false;
    }
    while (used < rest->len && rest->ptr[used] != ' ') {
        used++;
    }
    *word = (core_str_t){rest->ptr, used};
    return used > 0 && desksite_step_over(rest, used);
}

bool desksite_take_quoted(core_str_t *rest, core_str_t *inner) {
    size_t end = 1u;
    if (rest->ptr == NULL || rest->len < DESKSITE_QUOTES || rest->ptr[0] != '"') {
        return false;
    }
    while (end < rest->len && rest->ptr[end] != '"') {
        end++;
    }
    if (end == rest->len) {
        return false;
    }
    *inner = (core_str_t){rest->ptr + 1u, end - 1u};
    return desksite_step_over(rest, end + 1u);
}

bool desksite_find_word(const char *const *table, size_t count, core_str_t word, size_t *found) {
    for (size_t idx = 0; idx < count; idx++) {
        if (core_str_eq(word, core_str_from_cstr(table[idx]))) {
            *found = idx;
            return true;
        }
    }
    return false;
}

core_str_t desksite_host_str(const desksite_host_t *host) {
    return (core_str_t){host->name, host->len};
}

core_str_t desksite_path_str(const desksite_path_t *path) {
    return (core_str_t){path->text, path->len};
}

core_str_t desksite_text_str(const desksite_text_t *text) {
    return (core_str_t){text->text, text->len};
}
