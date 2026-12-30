#include "lib/view/layout/src/layout_internal.h"

enum { WORDS_MAX = 5, MOVE_WORDS = 4, INTO_WORDS = 5, NUMBER_WORDS = 3, SHORT_WORDS = 2 };
enum { VERB_AT, PANEL_AT, SIDE_AT, TARGET_AT, INTO_NUMBER_AT };
enum { SUBJECT_AT = 1, SETTING_AT = 2 };

typedef struct layout_line {
    core_str_t words[WORDS_MAX];
    uint32_t count;
    uint8_t reserved[4];
} layout_line;

static const char *const verbs[] = {[LAYOUT_MOVE] = "move",      [LAYOUT_ADD] = "add",         [LAYOUT_CLOSE] = "close",
                                    [LAYOUT_RESIZE] = "share",   [LAYOUT_SET_SIDE] = "side",   [LAYOUT_SET_TILE] = "tile",
                                    [LAYOUT_TO_TILES] = "tiles", [LAYOUT_TO_TABS] = "tabs",    [LAYOUT_OPEN] = "open",
                                    [LAYOUT_SET_PHONE] = "phone"};
static const char *const sides[] = {[LAYOUT_ANYWHERE] = "", [LAYOUT_INTO] = "into", [LAYOUT_LEFT] = "left", [LAYOUT_RIGHT] = "right",
                                    [LAYOUT_TOP] = "top",   [LAYOUT_BOTTOM] = "bottom", [LAYOUT_ON_SIDE] = "side"};
static const char *const areas[] = {[LAYOUT_SIDE_LEFT] = "left", [LAYOUT_SIDE_RIGHT] = "right", [LAYOUT_SIDE_BOTTOM] = "bottom"};
static const char *const folds[] = {[LAYOUT_NO_FOLD] = "", [LAYOUT_FOLD] = "fold", [LAYOUT_UNFOLD] = "unfold"};

enum { VERBS = sizeof verbs / sizeof verbs[0], SIDES = sizeof sides / sizeof sides[0], FOLDS = sizeof folds / sizeof folds[0] };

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

static layout_rc read_area(core_str_t word, layout_wish *wish) {
    wish->area = find_word(word, areas, LAYOUT_SIDES_MAX);
    return wish->area < LAYOUT_SIDES_MAX ? LAYOUT_OK : LAYOUT_WORD;
}

static layout_rc read_target(core_str_t word, layout_wish *wish) {
    wish->target = word;
    wish->whole = wish->side != LAYOUT_INTO && core_str_eq(word, core_str_from_cstr("."));
    return wish->whole || layout_is_name(word) ? LAYOUT_OK : LAYOUT_NAME;
}

static layout_rc read_place(const layout_line *line, layout_wish *wish) {
    uint32_t side = line->count < MOVE_WORDS ? (uint32_t)SIDES : find_word(line->words[SIDE_AT], sides, SIDES);
    if (side == SIDES || line->count != (side == LAYOUT_INTO ? INTO_WORDS : MOVE_WORDS)) return LAYOUT_WORD;
    if (side == LAYOUT_INTO && !layout_number(line->words[INTO_NUMBER_AT], &wish->number)) return LAYOUT_WORD;
    wish->side = side;
    return side == LAYOUT_ON_SIDE ? read_area(line->words[TARGET_AT], wish) : read_target(line->words[TARGET_AT], wish);
}

static layout_rc read_share(const layout_line *line, layout_wish *wish) {
    if (line->count != NUMBER_WORDS) return LAYOUT_WORD;
    if (!layout_number(line->words[SUBJECT_AT], &wish->number) || !layout_number(line->words[SETTING_AT], &wish->share)) return LAYOUT_WORD;
    return wish->share > LAYOUT_WHOLE ? LAYOUT_SHARE : LAYOUT_OK;
}

static layout_rc read_side(const layout_line *line, layout_wish *wish) {
    if (line->count != NUMBER_WORDS || read_area(line->words[SUBJECT_AT], wish) != LAYOUT_OK) return LAYOUT_WORD;
    if (layout_number(line->words[SETTING_AT], &wish->number)) return LAYOUT_OK;
    wish->fold = find_word(line->words[SETTING_AT], folds, FOLDS);
    return wish->fold < FOLDS ? LAYOUT_OK : LAYOUT_WORD;
}

static layout_rc read_number(const layout_line *line, layout_wish *wish) {
    bool is_tile = wish->verb == LAYOUT_SET_TILE;
    if (line->count != NUMBER_WORDS) return LAYOUT_WORD;
    wish->out = !is_tile && core_str_eq(line->words[SETTING_AT], core_str_from_cstr("-"));
    if (!wish->out && !layout_number(line->words[SETTING_AT], &wish->number)) return LAYOUT_WORD;
    return is_tile && (wish->number == 0 || wish->number > LAYOUT_COLUMNS_MAX) ? LAYOUT_COLUMNS : LAYOUT_OK;
}

static layout_rc read_panel(const layout_line *line, layout_wish *wish) {
    if (!layout_is_name(wish->panel)) return LAYOUT_NAME;
    if (wish->verb == LAYOUT_SET_TILE || wish->verb == LAYOUT_SET_PHONE) return read_number(line, wish);
    if (wish->verb == LAYOUT_MOVE || (wish->verb == LAYOUT_ADD && line->count > SHORT_WORDS)) return read_place(line, wish);
    return line->count == SHORT_WORDS ? LAYOUT_OK : LAYOUT_WORD;
}

layout_rc layout_words(core_str_t change, layout_wish *wish) {
    layout_line line;
    uint32_t verb;
    if (change.len > LAYOUT_CHANGE_MAX) return LAYOUT_LONG;
    if (!split_line(change, &line)) return LAYOUT_WORD;
    verb = find_word(line.words[VERB_AT], verbs, VERBS);
    if (verb == VERBS || line.count == 1) return LAYOUT_WORD;
    *wish = (layout_wish){.verb = verb, .panel = line.words[PANEL_AT]};
    if (verb == LAYOUT_SET_SIDE) return read_side(&line, wish);
    return verb == LAYOUT_RESIZE ? read_share(&line, wish) : read_panel(&line, wish);
}
