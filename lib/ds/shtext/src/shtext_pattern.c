#include <string.h>

#include "lib/ds/shtext/src/shtext_internal.h"

typedef struct pat_level {
    uint32_t mask;
    bool solid;
    bool empty_branch;
    bool has_or;
    bool has_edge;
} pat_level;

typedef struct pat_scan {
    core_str_t pattern;
    size_t place;
    bool extended;
    bool at_start;
    bool after_quant;
    bool last_solid;
    bool last_edge;
    bool unsure;
    bool begun;
    bool open_edge;
    bool word_end;
    uint32_t depth;
    uint32_t groups;
    uint32_t last_group;
    uint32_t repeated;
    pat_level levels[LINEMATCH_DEPTH];
} pat_scan;

enum { MORE_THAN_ONCE = 2, ESCAPED_SIGN = sizeof "\\n" - 1 };

static size_t colon_end(core_str_t pattern, size_t place) {
    core_str_t rest = shtext_behind(pattern, place + SHTEXT_CLASS_OPEN);
    size_t end = core_str_find(rest, core_str_from_cstr(":]"));
    return end == CORE_NPOS ? pattern.len : place + SHTEXT_CLASS_OPEN + end + SHTEXT_CLASS_CLOSE;
}

static size_t set_end(core_str_t pattern, size_t index) {
    size_t place = index + 1u;
    if (place < pattern.len && pattern.ptr[place] == '^') place++;
    if (place < pattern.len && pattern.ptr[place] == ']') place++;
    while (place < pattern.len) {
        if (pattern.ptr[place] == ']') return place;
        if (pattern.ptr[place] == '[' && place + 1u < pattern.len && pattern.ptr[place + 1u] == ':') {
            place = colon_end(pattern, place);
            continue;
        }
        place++;
    }
    return pattern.len;
}

static bool drop_in_set(shtext_regexp *regexp, size_t begin, size_t end, size_t *length) {
    char *text = regexp->text;
    for (size_t index = begin; index <= end; index++) {
        if (text[index] == '\\' && text[index + 1u] == regexp->delim) {
            if (regexp->delim == ':' || regexp->delim == '=' || text[index - 1u] == '-') return false;
            regexp->slashed = true;
            continue;
        }
        text[*length] = text[index];
        *length += 1u;
    }
    return true;
}

static size_t copy_sign(shtext_regexp *regexp, size_t place, size_t *length) {
    char *text = regexp->text;
    size_t end = text[place] == '\\' ? place + 1u : place;
    if (end >= regexp->length) return regexp->length;
    if (text[end] == regexp->delim) place = end;
    size_t bytes = end + 1u - place;
    memmove(text + *length, text + place, bytes);
    *length += bytes;
    return end;
}

bool shtext_drop_separators(shtext_regexp *regexp) {
    core_str_t old = {regexp->text, regexp->length};
    size_t length = 0;
    size_t place = 0;
    while (place < old.len) {
        size_t end = place;
        if (old.ptr[place] == '[') {
            end = set_end(old, place);
            if (end >= old.len || !drop_in_set(regexp, place, end, &length)) return false;
        } else {
            end = copy_sign(regexp, place, &length);
            if (end >= old.len) return false;
        }
        place = end + 1u;
    }
    regexp->length = length;
    return true;
}

static size_t parse_small_num(core_str_t pattern, size_t *place, uint32_t *out) {
    size_t count = 0;
    uint32_t value = 0;
    while (*place < pattern.len && shtext_is_digit(shtext_byte(pattern, *place))) {
        value = value * SHTEXT_TEN + (uint32_t)(shtext_byte(pattern, *place) - '0');
        if (value > MORE_THAN_ONCE) value = MORE_THAN_ONCE;
        *place += 1u;
        count++;
    }
    *out = value;
    return count;
}

static void begin_part(pat_scan *scan, bool solid, bool at_start) {
    pat_level *level = &scan->levels[scan->depth];
    level->solid = level->solid || scan->last_solid;
    scan->last_solid = solid;
    scan->last_edge = false;
    scan->after_quant = false;
    scan->at_start = at_start;
    scan->last_group = 0;
}

static bool scan_solid(pat_scan *scan) {
    begin_part(scan, true, false);
    return true;
}

static bool scan_edge(pat_scan *scan, bool at_start) {
    begin_part(scan, false, at_start);
    scan->last_edge = true;
    scan->levels[scan->depth].has_edge = true;
    return true;
}

static void end_branch(pat_scan *scan) {
    begin_part(scan, false, true);
    pat_level *level = &scan->levels[scan->depth];
    level->empty_branch = level->empty_branch || !level->solid;
    level->solid = false;
}

static bool scan_or(pat_scan *scan) {
    scan->levels[scan->depth].has_or = true;
    end_branch(scan);
    return true;
}

static bool mark_quant(pat_scan *scan, bool optional, bool over_one) {
    if (scan->last_edge || (!scan->extended && scan->after_quant)) return false;
    scan->after_quant = true;
    if (optional) scan->last_solid = false;
    if (over_one) scan->repeated |= scan->last_group;
    return true;
}

static bool read_brace(pat_scan *scan) {
    core_str_t end = core_str_from_cstr(scan->extended ? "}" : "\\}");
    size_t place = scan->place + end.len;
    uint32_t first = 0;
    uint32_t second = 0;
    size_t left = parse_small_num(scan->pattern, &place, &first);
    size_t right = 0;
    bool over_one = first > 1u;
    if (place < scan->pattern.len && scan->pattern.ptr[place] == ',') {
        place++;
        right = parse_small_num(scan->pattern, &place, &second);
        over_one = right == 0 || second > 1u;
    }
    if (left == 0 && right == 0) return false;
    if (!core_str_starts_with(shtext_behind(scan->pattern, place), end)) return false;
    scan->place = place + end.len;
    return mark_quant(scan, first == 0, over_one);
}

static bool scan_open(pat_scan *scan) {
    begin_part(scan, false, true);
    if (scan->depth + 1u >= LINEMATCH_DEPTH) return false;
    scan->depth++;
    scan->groups++;
    scan->levels[scan->depth] = (pat_level){.mask = scan->groups <= LINEMATCH_GROUPS ? (1u << scan->groups) : 0u};
    return true;
}

static bool scan_close(pat_scan *scan) {
    if (scan->depth == 0) return !scan->extended;
    end_branch(scan);
    pat_level inner = scan->levels[scan->depth];
    if (inner.has_or && (inner.empty_branch || inner.has_edge)) scan->unsure = true;
    scan->depth--;
    pat_level *outer = &scan->levels[scan->depth];
    outer->mask |= inner.mask;
    outer->has_edge = outer->has_edge || inner.has_edge;
    scan->at_start = false;
    scan->last_group = inner.mask;
    scan->last_solid = !inner.empty_branch;
    scan->last_edge = inner.has_edge;
    return true;
}

static bool is_word_edge(core_str_t pattern, size_t place) {
    if (pattern.ptr[place] != '\\' || place + 1u >= pattern.len) return false;
    char next = pattern.ptr[place + 1u];
    return next == 'b' || next == '<' || next == '>';
}

static bool scan_escape(pat_scan *scan, char next) {
    bool edge = is_word_edge(scan->pattern, scan->place);
    scan->place += ESCAPED_SIGN;
    if (next == 'B') return false;
    return edge ? scan_edge(scan, false) : scan_solid(scan);
}

static bool scan_basic_escape(pat_scan *scan, char next) {
    if (next == '{') return read_brace(scan);
    if (strchr("()+?|", next) == NULL) return scan_escape(scan, next);
    scan->place += ESCAPED_SIGN;
    if (next == '(') return scan_open(scan);
    if (next == ')') return scan_close(scan);
    return next == '|' ? scan_or(scan) : mark_quant(scan, next == '?', next == '+');
}

static bool scan_backslash(pat_scan *scan) {
    if (scan->place + 1u >= scan->pattern.len) return false;
    char next = scan->pattern.ptr[scan->place + 1u];
    if (next == '\0') return false;
    return scan->extended ? scan_escape(scan, next) : scan_basic_escape(scan, next);
}

static bool scan_set(pat_scan *scan) {
    size_t end = set_end(scan->pattern, scan->place);
    if (end >= scan->pattern.len) return false;
    scan->place = end + 1u;
    return scan_solid(scan);
}

static bool scan_extended_sign(pat_scan *scan, char sign) {
    if (sign == '{') return read_brace(scan);
    scan->place++;
    if (sign == '(') return scan_open(scan);
    if (sign == ')') return scan_close(scan);
    return sign == '|' ? scan_or(scan) : mark_quant(scan, sign != '+', sign != '?');
}

static bool scan_plain(pat_scan *scan) {
    char sign = scan->pattern.ptr[scan->place];
    if (sign == '[') return scan_set(scan);
    if (scan->extended && sign != '\0' && strchr("{()|*?+", sign) != NULL) return scan_extended_sign(scan, sign);
    scan->place++;
    if (sign == '^' || sign == '$') return scan_edge(scan, sign == '^' && scan->at_start);
    if (sign != '*') return scan_solid(scan);
    if (!scan->at_start) return mark_quant(scan, true, true);
    begin_part(scan, false, false);
    return true;
}

static void note_place(pat_scan *scan) {
    char sign = scan->pattern.ptr[scan->place];
    if (sign == '^' && scan->place == 0) return;
    if (sign == '$' && scan->place + 1u == scan->pattern.len) return;
    if (is_word_edge(scan->pattern, scan->place)) {
        scan->open_edge = scan->begun;
        scan->word_end = scan->word_end || scan->pattern.ptr[scan->place + 1u] == '>';
        return;
    }
    scan->unsure = scan->unsure || scan->open_edge;
    scan->begun = true;
}

bool shtext_scan_pattern(core_str_t pattern, bool extended, shtext_pattern *facts) {
    pat_scan scan = {.pattern = pattern, .extended = extended, .at_start = true};
    while (scan.place < pattern.len) {
        note_place(&scan);
        bool ok = pattern.ptr[scan.place] == '\\' ? scan_backslash(&scan) : scan_plain(&scan);
        if (!ok) return false;
    }
    if (scan.word_end && scan.groups != 0) return false;
    facts->repeated = scan.repeated;
    facts->unsure = scan.unsure || (scan.levels[0].has_or && scan.levels[0].has_edge);
    return true;
}
