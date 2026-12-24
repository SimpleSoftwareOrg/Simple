#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lib/view/layoutwords/tests/layoutwords_kit.h"

enum { LINE_BYTES = 4, HEAD_BYTES = 2, FORMS = 16, NAMES = 16, STARTS = 6, COUNTS = 10, OLD_BASES = 16, ROWS = 11, LINE_ROOM = 64, LINES_ROOM = 640 };

static const char *const starts[STARTS] = {
    "tabs(a)",
    "row(500:tabs(a,b),500:column(500:tabs(c),500:tabs(d)))",
    "row(500:column(500:row(500:column(500:tabs(a),500:tabs(b)),500:tabs(c)),500:tabs(d)),500:tabs(e,f))",
    "row(1:tabs(a),1:tabs(b),1:tabs(c),1:tabs(d),1:tabs(e),1:tabs(f),1:tabs(k),993:tabs(h,i,j))",
    "left(280:tabs(a));right(-300:column(500:tabs(b),500:tabs(c)));bottom(220:row(500:tabs(d),500:tabs(e)));tiles(2:f,1:g);phone(f,a,g)",
    "left(280:tabs(a));bottom(220:tabs(b,c*));tabs(d);phone(d)",
};

static const char *const forms[FORMS] = {
    "move N side S", "move N into N P", "move N D N", "move N D .", "add N", "add N side S", "add N D N", "add N into N P",
    "close N",       "share P H",       "side S F",   "side S H",   "tile N P", "tiles N",    "open N",    "phone N P",
};
static const char *const names[NAMES] = {"a", "b", "c", "d", "e", "f", "g", "h", "i", "j", "k", "a", "b", "c", "left", "A"};
static const char *const sides[] = {"left", "right", "bottom", "bottom"};
static const char *const directions[] = {"left", "right", "top", "bottom"};
static const char *const places[] = {"0", "1", "2", "-"};
static const char *const sizes[] = {"200", "320", "700", "2000"};
static const char *const folds[] = {"fold", "unfold", "fold", "beside"};

static const panels_row rows[ROWS] = {
    {.name = "a", .title = "A"}, {.name = "b", .title = "B"}, {.name = "c", .title = "C"}, {.name = "d", .title = "D"},
    {.name = "e", .title = "E"}, {.name = "f", .title = "F"}, {.name = "g", .title = "G"}, {.name = "h", .title = "H"},
    {.name = "i", .title = "I"}, {.name = "j", .title = "J"}, {.name = "k", .title = "K"},
};

static char g_former[LAYOUTHISTORY_TEXT_ROOM];
static layout g_before;
static layout g_after;

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static void require(bool holds) {
    if (!holds) abort();
}

static void begin(uint32_t start) {
    require(layoutwords_kit_begin(starts[start % STARTS]) == LAYOUT_OK);
    layoutwords_kit_use(rows, ROWS);
    layoutwords_kit_remember();
    memcpy(g_former, layoutwords_kit_text(), sizeof g_former);
    require(layout_read(&g_before, core_str_from_cstr(g_former)) == LAYOUT_OK);
}

static const layout_panel *find(const layout *tree, const char *name) {
    for (uint32_t panel = 0; panel < tree->panel_count; panel++) {
        if (strcmp(tree->panels[panel].name, name) == 0) return &tree->panels[panel];
    }
    return NULL;
}

static bool starts_with_one_of(core_str_t line, const char *const *words, size_t count) {
    for (size_t index = 0; index < count; index++) {
        if (core_str_starts_with(line, core_str_from_cstr(words[index]))) return true;
    }
    return false;
}

static bool is_moved_by_a_line(core_str_t lines, const char *name) {
    static const char *const others[] = {"open ", "side ", "share "};
    core_str_t line;
    core_str_t word;
    bool more = true;
    while (more) {
        more = core_str_split_once(lines, core_str_from_cstr(";"), &line, &lines);
        (void)core_str_split_once(line, core_str_from_cstr(" "), NULL, &word);
        (void)core_str_split_once(word, core_str_from_cstr(" "), &word, NULL);
        if (starts_with_one_of(line, others, sizeof others / sizeof others[0])) continue;
        if (core_str_eq(word, core_str_from_cstr(name))) return true;
    }
    return false;
}

static void check_name(const char *name, core_str_t lines) {
    const layoutwords_result *result = layoutwords_kit_result();
    const layout_panel *former = find(&g_before, name);
    const layout_panel *present = find(&g_after, name);
    bool other = former == NULL || present == NULL || former->columns != present->columns;
    uint32_t count = 0;
    if (former == NULL && present == NULL) return;
    for (uint32_t index = 0; index < result->count; index++) {
        if (strcmp(result->moved[index].name, name) != 0) continue;
        require((result->moved[index].what == LAYOUTWORDS_CLOSED) == (present == NULL));
        count++;
    }
    require(count <= 1);
    require(!other || count == 1);
    require(count == 0 || other || is_moved_by_a_line(lines, name));
}

static void check_tree(core_str_t lines) {
    static layout tree;
    static layout spare;
    core_str_t rest = lines;
    core_str_t line;
    bool more = true;
    bool opens = true;
    tree = g_before;
    while (more) {
        more = core_str_split_once(rest, core_str_from_cstr(";"), &line, &rest);
        opens = opens && core_str_starts_with(line, core_str_from_cstr("open "));
        require(layout_change(&tree, line, &spare) == LAYOUT_OK);
    }
    require(layout_read(&g_after, core_str_from_cstr(layoutwords_kit_text())) == LAYOUT_OK);
    require(memcmp(&tree, &g_after, sizeof tree) == 0);
    require(layoutwords_kit_result()->step == !opens);
}

static void check_undo(void) {
    if (!layoutwords_kit_result()->step) return;
    require(layoutwords_kit_press("undo") == LAYOUT_OK);
    require(strcmp(layoutwords_kit_text(), g_former) == 0);
}

static void check_texts(void) {
    static char bytes[LAYOUTWORDS_ANSWER_ROOM];
    core_buf_t text;
    require(core_buf_init(&text, bytes, sizeof bytes));
    require(layoutwords_answer(layoutwords_kit_screen(), layoutwords_kit_result(), layoutwords_kit_room(), &text));
    require(strlen(bytes) == core_buf_len(&text));
    require(core_buf_init(&text, bytes, LAYOUTWORDS_SHOW_ROOM));
    require(layoutwords_show(layoutwords_kit_screen(), layoutwords_kit_room(), &text));
    require(strlen(bytes) == core_buf_len(&text));
}

static void check(layoutwords_rc answer, core_str_t lines) {
    if (answer != LAYOUTWORDS_CHANGED) {
        require(layoutwords_kit_is_as_remembered());
        check_texts();
        return;
    }
    require(strcmp(layoutwords_kit_text(), g_former) != 0);
    check_tree(lines);
    for (uint32_t row = 0; row < ROWS; row++) check_name(rows[row].name, lines);
    check_texts();
    check_undo();
}

static const char *word_of(char sign, uint8_t byte) {
    switch (sign) {
        case 'N': return names[byte % NAMES];
        case 'S': return sides[byte % 4];
        case 'D': return directions[byte % 4];
        case 'P': return places[byte % 4];
        case 'H': return sizes[byte % 4];
        case 'F': return folds[byte % 4];
        default: return NULL;
    }
}

static void put_line(core_buf_t *line, const uint8_t *data) {
    const char *form = forms[data[0] % FORMS];
    uint32_t used = 1;
    for (size_t sign = 0; form[sign] != '\0'; sign++) {
        const char *word = word_of(form[sign], data[used % LINE_BYTES]);
        if (word == NULL) {
            core_buf_put_char(line, form[sign]);
            continue;
        }
        core_buf_put_str(line, core_str_from_cstr(word));
        used++;
    }
}

static bool is_wanted(layout *tree, core_str_t line, bool only_good) {
    static layout spare;
    return layout_change(tree, line, &spare) == LAYOUT_OK || !only_good;
}

static void put_lines(core_buf_t *lines, const uint8_t *data, size_t size) {
    static layout tree;
    char bytes[LINE_ROOM];
    core_buf_t line;
    uint32_t count = data[0] / STARTS % COUNTS;
    tree = g_before;
    for (size_t place = HEAD_BYTES; count > 0 && place + LINE_BYTES <= size; place += LINE_BYTES) {
        require(core_buf_init(&line, bytes, sizeof bytes));
        put_line(&line, data + place);
        if (!is_wanted(&tree, core_buf_str(&line), data[1] % 4 != 0)) continue;
        if (core_buf_len(lines) > 0) core_buf_put_char(lines, ';');
        core_buf_put_str(lines, core_buf_str(&line));
        count--;
    }
    require(!core_buf_overflow(lines));
}

static void check_lines(const uint8_t *data, size_t size) {
    static char bytes[LINES_ROOM];
    core_buf_t lines;
    uint32_t base = data[1] / 4 % OLD_BASES == 0 ? 2 : 1;
    begin(data[0]);
    require(core_buf_init(&lines, bytes, sizeof bytes));
    put_lines(&lines, data, size);
    check(layoutwords_kit_ask_from(base, bytes), core_buf_str(&lines));
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    core_str_t raw = {.ptr = (const char *)data, .len = size};
    if (size < HEAD_BYTES) return 0;
    begin(data[0]);
    if (core_str_find(raw, core_str_from_cstr(";")) == CORE_NPOS) check(layoutwords_kit_ask_line(raw), raw);
    check_lines(data, size);
    return 0;
}
