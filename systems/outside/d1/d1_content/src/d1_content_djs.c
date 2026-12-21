#include <string.h>

#include "systems/outside/d1/d1_content/src/d1_content_part.h"

enum { DJ_NAME_ROOM = D1_CONTENT_DJ_NAME_MAX + 4u };

typedef struct dj_scan {
    uint16_t used;
    uint8_t count;
    bool cut;
} dj_scan;

static bool is_space(unsigned char byte) {
    return byte == ' ' || byte == '\t' || byte == '\r' || byte == '\n';
}

static core_str_t trim_segment(core_str_t segment) {
    size_t start = 0;
    size_t finish = segment.len;
    while (start < finish && is_space((unsigned char)segment.ptr[start])) start++;
    while (finish > start && is_space((unsigned char)segment.ptr[finish - 1u])) finish--;
    return (core_str_t){segment.ptr + start, finish - start};
}

static size_t strip_breaks(core_str_t segment, char room[DJ_NAME_ROOM], bool *changed, bool *bad) {
    size_t len = 0;
    for (size_t index = 0; index < segment.len; index++) {
        unsigned char byte = (unsigned char)segment.ptr[index];
        if (byte == '\0') *bad = true;
        if (byte == '\n' || byte == '\r') {
            *changed = true;
            continue;
        }
        if (len < DJ_NAME_ROOM) {
            room[len] = (char)byte;
            len++;
        } else {
            *changed = true;
        }
    }
    return len;
}

static bool append_dj(char *dest, dj_scan *scan, const char *name, size_t name_len) {
    size_t kept = d1_content_utf8_prefix(name, name_len, D1_CONTENT_DJ_NAME_MAX);
    size_t extra = scan->count > 0u ? 1u : 0u;
    size_t next_used;
    if (kept < name_len) scan->cut = true;
    if (kept == 0u) return true;
    if (scan->count >= D1_CONTENT_DJS_COUNT_MAX || (size_t)scan->used + extra + kept > D1_CONTENT_DJS_MAX) {
        scan->cut = true;
        return false;
    }
    if (extra != 0u) {
        dest[scan->used] = '\n';
        scan->used++;
    }
    memcpy(dest + scan->used, name, kept);
    next_used = (size_t)scan->used + kept;
    if (next_used <= D1_CONTENT_DJS_MAX) scan->used = d1_content_u16(next_used);
    scan->count++;
    return true;
}

static bool take_segment(char *dest, dj_scan *scan, core_str_t raw) {
    core_str_t trimmed = trim_segment(raw);
    char room[DJ_NAME_ROOM];
    bool changed = false;
    bool bad = false;
    size_t len;
    if (trimmed.len == 0u) return true;
    len = strip_breaks(trimmed, room, &changed, &bad);
    if (changed) scan->cut = true;
    if (bad) {
        scan->cut = true;
        return true;
    }
    if (len == 0u) return true;
    return append_dj(dest, scan, room, len);
}

static void walk_djs(d1_content *content, core_str_t input) {
    dj_scan scan = {.used = 0, .count = 0, .cut = false};
    core_str_t rest = input;
    core_str_t piece = {NULL, 0};
    core_str_t next = {NULL, 0};
    bool keep_going = true;
    bool more = true;
    char *dest = content->text + d1_content_text_offset(D1_CONTENT_TEXT_DJS);
    if (!d1_content_utf8_no_nul(input.ptr, input.len)) {
        d1_content_mark_cut(content, D1_CONTENT_TEXT_DJS);
        return;
    }
    while (keep_going && more) {
        more = core_str_split_once(rest, (core_str_t){",", 1u}, &piece, &next);
        keep_going = take_segment(dest, &scan, piece);
        if (more) rest = next;
    }
    content->text_len[D1_CONTENT_TEXT_DJS] = scan.used;
    if (scan.cut) d1_content_mark_cut(content, D1_CONTENT_TEXT_DJS);
}

void d1_content_set_djs(d1_content *content, const jpull_tok_t *tok) {
    if (tok->kind == JP_NULL) return;
    if (tok->kind != JP_STRING || tok->overlong) {
        d1_content_mark_cut(content, D1_CONTENT_TEXT_DJS);
        return;
    }
    walk_djs(content, tok->text);
}
