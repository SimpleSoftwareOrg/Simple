#include <string.h>

#include "lib/ds/shfind/src/shfind_internal.h"

enum { GLOB_MOST = 200, GLOB_ROOM = 256 };
enum { BEHIND_RANGE_FROM_DASH = 2, HIGH_FROM_LOW = 2, DOUBLE_STAR = sizeof "**" - 1, ESCAPED_SIGN = sizeof "\\*" - 1 };

enum { NO_RANGE_SIGN, DIGIT, SMALL_LETTER, CAPITAL_LETTER };

typedef struct glob_match {
    size_t sign;
    size_t star;
    size_t from;
    size_t index;
} glob_match;

static size_t class_begin(core_str_t glob, size_t open) {
    size_t index = open + 1u;
    return index < glob.len && (glob.ptr[index] == '!' || glob.ptr[index] == '^') ? index + 1u : index;
}

static size_t class_end(core_str_t glob, size_t open) {
    size_t index = class_begin(glob, open) + 1u;
    while (index < glob.len && glob.ptr[index] != ']') index++;
    return index;
}

static uint8_t kind_of(uint8_t byte) {
    if (shfind_is_digit(byte)) return DIGIT;
    if (!shfind_is_letter(byte)) return NO_RANGE_SIGN;
    return byte >= 'a' ? SMALL_LETTER : CAPITAL_LETTER;
}

static bool range_ok(core_str_t glob, size_t dash, size_t end) {
    uint8_t low = shfind_byte(glob, dash - 1u);
    uint8_t high = shfind_byte(glob, dash + 1u);
    if (kind_of(low) == NO_RANGE_SIGN || kind_of(low) != kind_of(high) || low > high) return false;
    return dash + BEHIND_RANGE_FROM_DASH >= end || glob.ptr[dash + BEHIND_RANGE_FROM_DASH] != '-';
}

static bool class_ok(core_str_t glob, size_t open) {
    size_t begin = class_begin(glob, open);
    size_t end = class_end(glob, open);
    if (end >= glob.len) return false;
    for (size_t index = begin; index < end; index++) {
        if (shfind_one_of(glob.ptr[index], "\\[/{},") || shfind_byte(glob, index) > '~') return false;
        bool dash = glob.ptr[index] == '-' && index != begin && index + 1u != end;
        if (dash && !range_ok(glob, index, end)) return false;
    }
    return true;
}

static bool signs_ok(core_str_t glob) {
    for (size_t index = 0; index < glob.len; index++) {
        if (glob.ptr[index] == '\\') {
            index++;
            if (index == glob.len) return false;
        } else if (glob.ptr[index] == '[') {
            if (!class_ok(glob, index)) return false;
            index = class_end(glob, index);
        }
    }
    return true;
}

static bool has_way(core_str_t ways) {
    for (size_t index = 0; index < ways.len; index++) {
        if (ways.ptr[index] != ',') return true;
    }
    return false;
}

static bool braces_ok(core_str_t glob) {
    size_t open = core_str_find(glob, core_str_from_cstr("{"));
    size_t shut = core_str_find(glob, core_str_from_cstr("}"));
    if (open == CORE_NPOS && shut == CORE_NPOS) return true;
    if (open == CORE_NPOS || shut == CORE_NPOS || shut < open || core_str_find(glob, core_str_from_cstr("\\")) != CORE_NPOS) return false;
    core_str_t rest = shfind_behind(glob, open + 1u);
    core_str_t inside = shfind_part(glob, open + 1u, shut);
    if (!has_way(inside) || core_str_find(shfind_behind(glob, shut + 1u), core_str_from_cstr("}")) != CORE_NPOS) return false;
    return core_str_find(rest, core_str_from_cstr("{")) == CORE_NPOS && core_str_find(inside, core_str_from_cstr("/")) == CORE_NPOS;
}

static bool stars_ok(core_str_t glob) {
    for (size_t index = 0; index + 1u < glob.len; index++) {
        if (glob.ptr[index] != '*' || glob.ptr[index + 1u] != '*') continue;
        if (index != 0 && glob.ptr[index - 1u] != '/') return false;
        if (index + DOUBLE_STAR < glob.len && glob.ptr[index + DOUBLE_STAR] != '/') return false;
        index++;
    }
    return true;
}

static core_str_t bare_glob(core_str_t glob) {
    if (glob.len != 0 && glob.ptr[0] == '!') glob = shfind_behind(glob, 1);
    if (glob.len != 0 && glob.ptr[0] == '/') glob = shfind_behind(glob, 1);
    if (glob.len != 0 && glob.ptr[glob.len - 1u] == '/') glob.len--;
    return glob;
}

static bool is_edge(char byte) {
    return shfind_one_of(byte, "/ \t\r\n");
}

bool shfind_glob_ok(const shfind_run *run, core_str_t glob) {
    if (glob.len == 0 || glob.len > GLOB_MOST || !signs_ok(glob)) return false;
    if (!run->ripgrep) return true;
    core_str_t bare = bare_glob(glob);
    if (bare.len == 0 || is_edge(bare.ptr[0]) || is_edge(bare.ptr[bare.len - 1u])) return false;
    return !shfind_one_of(glob.ptr[glob.len - 1u], " \t\r\n") && braces_ok(bare) && stars_ok(bare);
}

static bool in_class(core_str_t glob, size_t open, uint8_t byte) {
    size_t begin = class_begin(glob, open);
    size_t end = class_end(glob, open);
    bool found = false;
    for (size_t index = begin; index < end; index++) {
        uint8_t low = shfind_byte(glob, index);
        uint8_t high = low;
        if (index + HIGH_FROM_LOW < end && glob.ptr[index + 1u] == '-') {
            index += HIGH_FROM_LOW;
            high = shfind_byte(glob, index);
        }
        found = found || (byte >= low && byte <= high);
    }
    return found == (begin == open + 1u);
}

static size_t match_one(core_str_t glob, size_t sign, uint8_t byte) {
    if (sign >= glob.len) return 0;
    char wanted = glob.ptr[sign];
    if (wanted == '?') return 1;
    if (wanted == '[') return in_class(glob, sign, byte) ? class_end(glob, sign) + 1u - sign : 0;
    if (wanted == '\\') return shfind_byte(glob, sign + 1u) == byte ? ESCAPED_SIGN : 0;
    return shfind_byte(glob, sign) == byte ? 1 : 0;
}

static size_t behind_stars(core_str_t glob, size_t sign) {
    while (sign < glob.len && glob.ptr[sign] == '*') sign++;
    return sign;
}

static size_t behind_sign(core_str_t text, size_t index, bool whole) {
    index++;
    while (whole && shfind_is_rest(text, index)) index++;
    return index;
}

static bool take_one(glob_match *match, core_str_t glob, core_str_t text) {
    size_t taken = match_one(glob, match->sign, shfind_byte(text, match->index));
    if (taken == 0) return false;
    match->index = behind_sign(text, match->index, shfind_one_of(glob.ptr[match->sign], "?["));
    match->sign += taken;
    return true;
}

bool shfind_glob_match(core_str_t glob, core_str_t text) {
    glob_match match = {.star = CORE_NPOS};
    while (match.index < text.len) {
        size_t behind = behind_stars(glob, match.sign);
        if (behind != match.sign) {
            match.sign = behind;
            match.star = behind;
            match.from = match.index;
        }
        if (take_one(&match, glob, text)) continue;
        if (match.star == CORE_NPOS) return false;
        match.from = behind_sign(text, match.from, true);
        match.index = match.from;
        match.sign = match.star;
    }
    return behind_stars(glob, match.sign) == glob.len;
}

core_str_t shfind_base(core_str_t path) {
    size_t from = path.len;
    while (from != 0 && path.ptr[from - 1u] != '/') from--;
    return shfind_behind(path, from);
}

static core_str_t first_part(core_str_t path) {
    size_t slash = core_str_find(path, core_str_from_cstr("/"));
    return slash == CORE_NPOS ? path : shfind_part(path, 0, slash);
}

static core_str_t next_parts(core_str_t path) {
    size_t slash = core_str_find(path, core_str_from_cstr("/"));
    return slash == CORE_NPOS ? (core_str_t){0} : shfind_behind(path, slash + 1u);
}

static bool match_parts(core_str_t glob, core_str_t path) {
    core_str_t star = {0};
    core_str_t from = {0};
    while (path.len != 0) {
        core_str_t part = first_part(glob);
        bool deep = shfind_is(part, "**");
        if (!deep && glob.len != 0 && shfind_glob_match(part, first_part(path))) {
            glob = next_parts(glob);
            path = next_parts(path);
            continue;
        }
        if (!deep && star.len == 0) return false;
        if (deep) star = next_parts(glob);
        if (star.len == 0) return true;
        from = deep ? path : next_parts(from);
        path = from;
        glob = star;
    }
    return glob.len == 0;
}

static bool match_path(core_str_t glob, core_str_t path) {
    bool anchored = core_str_find(glob, core_str_from_cstr("/")) != CORE_NPOS;
    if (glob.ptr[0] == '/') glob = shfind_behind(glob, 1);
    return anchored ? match_parts(glob, path) : shfind_glob_match(glob, shfind_base(path));
}

static size_t append(char *text, size_t length, core_str_t part) {
    if (part.len != 0) memcpy(text + length, part.ptr, part.len);
    return length + part.len;
}

bool shfind_glob_match_path(core_str_t glob, core_str_t path) {
    char text[GLOB_ROOM];
    core_str_t head = {0};
    core_str_t ways = {0};
    core_str_t tail = {0};
    bool more = true;
    if (!core_str_split_once(glob, core_str_from_cstr("{"), &head, &ways)) return match_path(glob, path);
    core_str_halve(ways, core_str_from_cstr("}"), &ways, &tail);
    size_t begin = append(text, 0, head);
    while (more) {
        core_str_t way = {0};
        more = core_str_split_once(ways, core_str_from_cstr(","), &way, &ways);
        size_t length = append(text, append(text, begin, way), tail);
        if (way.len != 0 && match_path((core_str_t){text, length}, path)) return true;
    }
    return false;
}
