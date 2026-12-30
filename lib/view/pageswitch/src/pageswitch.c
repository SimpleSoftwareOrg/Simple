#include "lib/base/core/parse.h"
#include "lib/view/pageswitch/pageswitch.h"

#include <string.h>

static const char PAGESWITCH_EMPTY[] = "(empty)";
static const char PAGESWITCH_UNREADABLE[] = "(not readable)";

static bool pageswitch_blank(unsigned char sign) {
    return sign == ' ' || sign == '\t';
}

static core_str_t pageswitch_trim(core_str_t entry) {
    size_t start = 0;
    size_t finish = entry.len;
    if (finish == 0 || entry.ptr == NULL) return (core_str_t){.ptr = NULL, .len = 0};
    while (start < finish && pageswitch_blank((unsigned char)entry.ptr[start])) {
        start++;
    }
    while (finish > start && pageswitch_blank((unsigned char)entry.ptr[finish - 1u])) {
        finish--;
    }
    return (core_str_t){.ptr = entry.ptr + start, .len = finish - start};
}

static bool pageswitch_printable(core_str_t entry) {
    for (size_t index = 0; index < entry.len; index++) {
        unsigned char sign = (unsigned char)entry.ptr[index];
        if (core_ascii_control(sign) || sign > CORE_ASCII_DELETE) return false;
    }
    return true;
}

static void pageswitch_set_bad(pageswitch_result *result, core_str_t text) {
    size_t shown = text.len < PAGESWITCH_BAD_BYTES ? text.len : PAGESWITCH_BAD_BYTES;
    result->understood = false;
    result->bad_len = shown & UINT8_MAX;
    if (shown > 0) memcpy(result->bad, text.ptr, shown);
    result->bad[shown] = '\0';
}

static bool pageswitch_fail(pageswitch_result *result, core_str_t entry) {
    if (entry.len == 0) {
        pageswitch_set_bad(result, core_str_from_cstr(PAGESWITCH_EMPTY));
        return false;
    }
    if (!pageswitch_printable(entry)) {
        pageswitch_set_bad(result, core_str_from_cstr(PAGESWITCH_UNREADABLE));
        return false;
    }
    pageswitch_set_bad(result, entry);
    return false;
}

static size_t pageswitch_find(core_str_t entry, const char *const *names, size_t count) {
    for (size_t index = 0; index < count; index++) {
        if (names[index] != NULL && core_str_eq(entry, core_str_from_cstr(names[index]))) return index;
    }
    return count;
}

static bool pageswitch_valid_args(core_str_t line, const char *const *names, size_t count, pageswitch_result *result) {
    if (result == NULL) return false;
    memset(result, 0, sizeof *result);
    if (count > PAGESWITCH_MAX_NAMES || (count > 0 && names == NULL)) return pageswitch_fail(result, core_str_from_cstr(PAGESWITCH_UNREADABLE));
    if (line.len > 0 && line.ptr == NULL) return pageswitch_fail(result, core_str_from_cstr(PAGESWITCH_UNREADABLE));
    return true;
}

static bool pageswitch_step(core_str_t *rest, bool *saw_comma, core_str_t *entry) {
    core_str_t tail = {NULL, 0};
    bool split = core_str_split_once(*rest, core_str_from_cstr(","), entry, &tail);
    *rest = split ? tail : (core_str_t){NULL, 0};
    *saw_comma = *saw_comma || split;
    *entry = pageswitch_trim(*entry);
    return split;
}

bool pageswitch_read_known(core_str_t line, const char *const *names, size_t count, pageswitch_result *result) {
    core_str_t rest = line;
    bool saw_comma = false;
    bool more = true;
    if (!pageswitch_valid_args(line, names, count, result)) return false;
    result->understood = true;
    while (more) {
        core_str_t entry = {NULL, 0};
        more = pageswitch_step(&rest, &saw_comma, &entry);
        if (entry.len == 0 && !saw_comma) break;
        size_t found = entry.len == 0 ? count : pageswitch_find(entry, names, count);
        if (found < count) result->bits |= UINT64_C(1) << found;
        if (found == count && result->understood) (void)pageswitch_fail(result, entry);
    }
    return result->understood;
}

bool pageswitch_read(core_str_t line, const char *const *names, size_t count, pageswitch_result *result) {
    if (pageswitch_read_known(line, names, count, result)) return true;
    if (result != NULL) result->bits = 0;
    return false;
}
