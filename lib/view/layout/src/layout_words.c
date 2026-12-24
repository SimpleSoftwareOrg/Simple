#include "lib/view/layout/src/layout_internal.h"

enum { WORDS_MAX = 5, MOVE_WORDS = 4, INTO_WORDS = 5, CLOSE_WORDS = 2, ADD_WORDS = 2, SHARE_WORDS = 3 };

typedef struct layout_line {
    core_str_t words[WORDS_MAX];
    uint32_t count;
    uint8_t reserved[4];
} layout_line;

static const char *const verbs[] = {[LAYOUT_MOVE] = "move", [LAYOUT_ADD] = "add", [LAYOUT_CLOSE] = "close", [LAYOUT_RESIZE] = "share"};
static const char *const sides[] = {[LAYOUT_ANYWHERE] = "", [LAYOUT_INTO] = "into", [LAYOUT_LEFT] = "left", [LAYOUT_RIGHT] = "right",
                                    [LAYOUT_TOP] = "top",   [LAYOUT_BOTTOM] = "bottom"};

enum { VERBS = sizeof verbs / sizeof verbs[0], SIDES = sizeof sides / sizeof sides[0] };

static bool split_line(core_str_t text, layout_line *line) {
    bool more = true;
    line->count = 0;
    while (more) {
        if (line->count == WORDS_MAX) return false;
        more = core_str_split_once(text, core_str_from_cstr(" "), &line->words[line->count], &text);
        if (line->words[line->count].len == 0) return false;
        line->count++;
    }
    return true;
}

static uint32_t find_word(core_str_t word, const char *const *list, uint32_t count) {
    uint32_t index = 0;
    while (index < count && !core_str_eq(word, core_str_from_cstr(list[index]))) index++;
    return index;
}

static layout_rc read_place(const layout_line *line, layout_wish *wish) {
    uint32_t side = line->count < MOVE_WORDS ? (uint32_t)SIDES : find_word(line->words[2], sides, SIDES);
    if (side == SIDES || line->count != (side == LAYOUT_INTO ? INTO_WORDS : MOVE_WORDS)) return LAYOUT_WORD;
    if (side == LAYOUT_INTO && !layout_number(line->words[4], &wish->number)) return LAYOUT_WORD;
    wish->side = side;
    wish->target = line->words[3];
    wish->whole = side != LAYOUT_INTO && core_str_eq(wish->target, core_str_from_cstr("."));
    return wish->whole || layout_is_name(wish->target) ? LAYOUT_OK : LAYOUT_NAME;
}

static layout_rc read_share(const layout_line *line, layout_wish *wish) {
    if (line->count != SHARE_WORDS) return LAYOUT_WORD;
    if (!layout_number(line->words[1], &wish->number) || !layout_number(line->words[2], &wish->share)) return LAYOUT_WORD;
    return wish->share > LAYOUT_WHOLE ? LAYOUT_SHARE : LAYOUT_OK;
}

static layout_rc read_panel(const layout_line *line, layout_wish *wish) {
    if (!layout_is_name(wish->panel)) return LAYOUT_NAME;
    if (wish->verb == LAYOUT_CLOSE) return line->count == CLOSE_WORDS ? LAYOUT_OK : LAYOUT_WORD;
    if (wish->verb == LAYOUT_ADD && line->count == ADD_WORDS) return LAYOUT_OK;
    return read_place(line, wish);
}

layout_rc layout_words(core_str_t change, layout_wish *wish) {
    layout_line line;
    uint32_t verb;
    if (change.len > LAYOUT_CHANGE_MAX) return LAYOUT_LONG;
    if (!split_line(change, &line)) return LAYOUT_WORD;
    verb = find_word(line.words[0], verbs, VERBS);
    if (verb == VERBS || line.count == 1) return LAYOUT_WORD;
    *wish = (layout_wish){.verb = verb, .panel = line.words[1]};
    return verb == LAYOUT_RESIZE ? read_share(&line, wish) : read_panel(&line, wish);
}
