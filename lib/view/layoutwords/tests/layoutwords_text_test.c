#include <string.h>

#include "ctest/ctest.h"
#include "lib/view/layoutwords/tests/layoutwords_kit.h"

enum { REASON_ROWS = 17, FULL_ROWS = 24, TITLE_ROOM = 49, LINE_ROOM = 128, EXAMPLES = 12, LITTLE = 100, FULL_LAYOUT_ROOM = 641, FULLEST_SHOW = 4439 };

typedef struct refused_line {
    const char *layout;
    const char *line;
    const char *words;
    layout_rc reason;
    uint8_t reserved[4];
} refused_line;

static const char screen_words[] =
    "revision 1\n"
    "layout left(280:tabs(runs));row(600:tabs(alarms,log),400:tabs(machines))\n"
    "open: runs \"Runs\", alarms \"Alarms\", log \"Log\", machines \"Machines\"\n"
    "closed: cost \"Cost\", queue \"Queue\"\n"
    "You can send 1 to 8 lines with this revision. All are done or none. Examples:\n"
    "move cost side left: to a side: left, right or bottom\n"
    "move cost into runs 0: into the group of runs, at this place, counted from 0\n"
    "move cost left runs: beside runs, both visible: left, right, top or bottom; with . in place of runs beside everything\n"
    "add cost: a closed panel comes; it takes the same places as move\n"
    "close cost: the panel goes; it can be added again\n"
    "share 1 700: of the two parts beside bar 1 the first gets 700 of 1000 of their room; bar 1 is the first comma between two parts\n"
    "side left 320: the size of a side, 160 to 960\n"
    "side left fold: a side is hidden and kept; unfold shows it\n"
    "tiles cost: the group of cost becomes tiles that are all visible; tabs cost turns it back\n"
    "tile cost 2: the width of a tile, 1 to 4\n"
    "open alarms: this tab is in front; the person cannot undo it\n"
    "phone alarms 0: the first panel on a narrow screen; with - it leaves that order\n";

static const panels_row reason_rows[REASON_ROWS] = {
    {.name = "a", .title = "A"}, {.name = "b", .title = "B"}, {.name = "c", .title = "C"}, {.name = "d", .title = "D"}, {.name = "e", .title = "E"},
    {.name = "f", .title = "F"}, {.name = "g", .title = "G"}, {.name = "h", .title = "H"}, {.name = "i", .title = "I"}, {.name = "j", .title = "J"},
    {.name = "k", .title = "K"}, {.name = "l", .title = "L"}, {.name = "m", .title = "M"}, {.name = "n", .title = "N"}, {.name = "o", .title = "O"},
    {.name = "p", .title = "P"}, {.name = "q", .title = "Q"},
};

static const char two_tabs[] = "tabs(a,b)";
static const char two_groups[] = "row(500:tabs(a),500:tabs(b))";

static const refused_line refused_lines[] = {
    {two_tabs, "close nnnnnnnnnnnnnnnnnnnnnnnnnnnnnnnnnnnnnnnnnnnnnnnnnnnnnnnnnnnnnnnnnnnnnnnnnnnnnnnnnnnnnnnnnnn",
     "the line or the layout would be too long.", LAYOUT_LONG, {0}},
    {two_tabs, "undo", "this is no line of a layout. See the examples of show.", LAYOUT_WORD, {0}},
    {two_tabs, "close A", "a name has small letters, digits and _ only.", LAYOUT_NAME, {0}},
    {two_tabs, "close c", "this panel does not stand on the screen. add brings a closed one.", LAYOUT_UNKNOWN, {0}},
    {two_groups, "share 1 1001", "a share is 0 to 1000.", LAYOUT_SHARE, {0}},
    {two_groups, "share 2 500", "there is no such bar. Bars are counted from 1 in the order of the text.", LAYOUT_BAR, {0}},
    {two_groups, "move a into b 2", "there is no such place. Places are counted from 0.", LAYOUT_PLACE, {0}},
    {"tiles(1:a)", "tile a 5", "a tile is 1 to 4 columns wide.", LAYOUT_COLUMNS, {0}},
    {"tabs(a)", "add a", "this panel stands on the screen already. move moves it.", LAYOUT_THERE, {0}},
    {"tabs(a)", "close a", "the last panel of the middle stays. Add another one there first.", LAYOUT_LAST, {0}},
    {"tabs(a)", "side left fold", "there is no such side. move cost side left makes one.", LAYOUT_NO_SIDE, {0}},
    {"tabs(a)", "tile a 2", "this panel is no tile. tiles cost makes tiles.", LAYOUT_NO_TILE, {0}},
    {"row(500:tabs(a,b,c,d,e,f,g,h),500:tabs(i,j,k,l,m,n,o,p))", "add q", "a screen has at most 16 panels. Close one first.", LAYOUT_PANELS, {0}},
    {"tabs(a,b,c,d,e,f,g,h)", "add i", "a group has at most 8 panels. Choose another group.", LAYOUT_TABS, {0}},
    {"row(125:tabs(a),125:tabs(b),125:tabs(c),125:tabs(d),125:tabs(e),125:tabs(f),125:tabs(g),125:tabs(h,i))", "add j left a",
     "a screen has at most 8 groups. Put it into a group.", LAYOUT_GROUPS, {0}},
    {"row(500:column(500:row(500:column(500:tabs(a),500:tabs(b)),500:tabs(c)),500:tabs(d)),500:tabs(e,f))", "move f left a",
     "the parts would lie too deep inside each other. Choose another place.", LAYOUT_DEPTH, {0}},
    {"left(280:tabs(a));tabs(b,c)", "tiles a", "a side takes only groups in one direction and no tiles.", LAYOUT_INSIDE, {0}},
};

static void begin(ctest_t *test, const char *layout) {
    CHECK_EQ_I64(test, layoutwords_kit_begin(layout), LAYOUT_OK);
    layoutwords_kit_use(layoutwords_kit_rows, LAYOUTWORDS_KIT_ROWS_OF_TEXTS);
}

static const char *answer_to(ctest_t *test, const char *lines) {
    begin(test, layoutwords_kit_layout);
    CHECK_EQ_I64(test, layoutwords_kit_ask(lines), LAYOUTWORDS_CHANGED);
    return layoutwords_kit_answer();
}

static void t_the_screen_as_text(ctest_t *test) {
    begin(test, layoutwords_kit_layout);
    CHECK_EQ_STR(test, layoutwords_kit_show(), screen_words);
}

static void t_all_open_none_closed(ctest_t *test) {
    begin(test, "tabs(runs,old)");
    layoutwords_kit_use(layoutwords_kit_rows, 1);
    CHECK(test, layoutwords_kit_says(layoutwords_kit_show(), "open: runs \"Runs\", old \"old\""));
    CHECK(test, layoutwords_kit_says(layoutwords_kit_show(), "closed: none"));
}

static layout_rc change_by(const char *layout, core_str_t line) {
    static struct layout tree;
    static struct layout spare;
    layout_rc fault = layout_read(&tree, core_str_from_cstr(layout));
    return fault == LAYOUT_OK ? layout_change(&tree, line, &spare) : fault;
}

static void t_every_example_is_a_good_line(ctest_t *test) {
    static const char crowded[] = "left(280:tabs(log));row(500:tiles(1:cost,1:runs),500:tabs(alarms,machines))";
    core_str_t rest;
    core_str_t line;
    core_str_t example;
    uint32_t count = 0;
    begin(test, layoutwords_kit_layout);
    CHECK(test, core_str_split_once(core_str_from_cstr(layoutwords_kit_show()), core_str_from_cstr("Examples:\n"), NULL, &rest));
    while (core_str_split_once(rest, core_str_from_cstr("\n"), &line, &rest)) {
        bool adds = core_str_starts_with(line, core_str_from_cstr("add "));
        CHECK(test, core_str_split_once(line, core_str_from_cstr(": "), &example, NULL));
        CHECK_EQ_I64(test, change_by(adds ? layoutwords_kit_layout : crowded, example), LAYOUT_OK);
        count++;
    }
    CHECK_EQ_U64(test, count, EXAMPLES);
}

static void t_the_new_screen_in_words(ctest_t *test) {
    CHECK_EQ_STR(test, answer_to(test, "add cost side left"),
                 "Cost now stands at the left, beside Runs.\nThe person can undo this with one press.\nrevision 2\n"
                 "layout left(280:tabs(runs,cost*));row(600:tabs(alarms,log),400:tabs(machines))\n");
    CHECK(test, layoutwords_kit_says(answer_to(test, "move machines bottom alarms"), "Machines now stands in the middle, on its own."));
    CHECK(test, layoutwords_kit_says(answer_to(test, "move log side bottom"), "Log now stands at the bottom, on its own."));
    CHECK(test, layoutwords_kit_says(answer_to(test, "add cost into alarms 1"), "Cost now stands in the middle, beside Alarms, Log."));
    CHECK(test, layoutwords_kit_says(answer_to(test, "close log"), "Log is closed."));
    CHECK(test, layoutwords_kit_says(answer_to(test, "side left fold;add cost side left"),
                                     "Cost now stands at the left, beside Runs; this side is folded."));
    CHECK(test, layoutwords_kit_says(answer_to(test, "side left fold;add cost"), "Cost now stands in the middle, beside Alarms, Log."));
}

static void t_each_refusal_has_its_words(ctest_t *test) {
    char bytes[LINE_ROOM];
    core_buf_t text;
    for (size_t index = 0; index < sizeof refused_lines / sizeof refused_lines[0]; index++) {
        const refused_line *one = &refused_lines[index];
        CHECK_EQ_I64(test, layoutwords_kit_begin(one->layout), LAYOUT_OK);
        layoutwords_kit_use(reason_rows, REASON_ROWS);
        CHECK_EQ_I64(test, layoutwords_kit_ask(one->line), LAYOUTWORDS_BAD_LINE);
        CHECK_EQ_U64(test, layoutwords_kit_result()->line, 1);
        CHECK_EQ_I64(test, layoutwords_kit_result()->reason, one->reason);
        CHECK(test, core_buf_init(&text, bytes, sizeof bytes));
        core_buf_put_str(&text, core_str_from_cstr("Nothing was changed. Line 1 was refused: "));
        core_buf_put_str(&text, core_str_from_cstr(one->words));
        CHECK(test, layoutwords_kit_says(layoutwords_kit_answer(), core_buf_cstr(&text)));
    }
}

static void put_names(core_buf_t *text, char names[FULL_ROWS][LAYOUT_NAME_MAX + 1], uint32_t first) {
    for (uint32_t panel = first; panel < first + LAYOUT_TABS_MAX; panel++) {
        if (panel > first) core_buf_put_char(text, ',');
        core_buf_put_str(text, core_str_from_cstr(names[panel]));
    }
}

static const char *full_layout(char names[FULL_ROWS][LAYOUT_NAME_MAX + 1], bool phone) {
    static char bytes[FULL_LAYOUT_ROOM];
    core_buf_t text;
    if (!core_buf_init(&text, bytes, sizeof bytes)) return "";
    core_buf_put_str(&text, core_str_from_cstr("column(500:tabs("));
    put_names(&text, names, 0);
    core_buf_put_str(&text, core_str_from_cstr("),500:tabs("));
    put_names(&text, names, LAYOUT_TABS_MAX);
    core_buf_put_str(&text, core_str_from_cstr(phone ? "));phone(" : "))"));
    if (phone) put_names(&text, names, 0);
    if (phone) core_buf_put_char(&text, ')');
    return core_buf_cstr(&text);
}

static void fill_names(char names[FULL_ROWS][LAYOUT_NAME_MAX + 1], char letter) {
    for (uint32_t row = 0; row < FULL_ROWS; row++) {
        memset(names[row], letter, LAYOUT_NAME_MAX);
        names[row][0] = "abcdefghijklmnopqrstuvwx"[row];
    }
}

static void begin_full(ctest_t *test, char letter_of_the_open, bool phone) {
    static char names[FULL_ROWS][LAYOUT_NAME_MAX + 1];
    static char open[FULL_ROWS][LAYOUT_NAME_MAX + 1];
    static char title[TITLE_ROOM];
    static panels_row rows[FULL_ROWS];
    memset(title, 't', sizeof title - 1);
    fill_names(names, 'x');
    fill_names(open, letter_of_the_open);
    for (uint32_t row = 0; row < FULL_ROWS; row++) rows[row] = (panels_row){.name = names[row], .title = title};
    CHECK_EQ_I64(test, layoutwords_kit_begin(full_layout(open, phone)), LAYOUT_OK);
    layoutwords_kit_use(rows, FULL_ROWS);
}

static void t_the_fullest_screen_fits(ctest_t *test) {
    char bytes[LITTLE];
    core_buf_t text;
    begin_full(test, 'x', false);
    CHECK(test, strlen(layoutwords_kit_show()) > LAYOUTWORDS_SHOW_ROOM / 2);
    CHECK_EQ_I64(test, layoutwords_kit_ask("tiles axxxxxxxxxxxxxxxxxxxxxxx;tiles ixxxxxxxxxxxxxxxxxxxxxxx"), LAYOUTWORDS_CHANGED);
    CHECK_EQ_U64(test, layoutwords_kit_result()->count, LAYOUT_PANELS_MAX);
    CHECK(test, strlen(layoutwords_kit_answer()) > LAYOUTWORDS_ANSWER_ROOM / 2);
    CHECK(test, core_buf_init(&text, bytes, sizeof bytes));
    CHECK(test, !layoutwords_answer(layoutwords_kit_screen(), layoutwords_kit_result(), layoutwords_kit_room(), &text));
    CHECK(test, core_buf_init(&text, bytes, sizeof bytes));
    CHECK(test, !layoutwords_show(layoutwords_kit_screen(), layoutwords_kit_room(), &text));
}

static void t_open_panels_without_a_row_fit_too(ctest_t *test) {
    begin_full(test, 'y', true);
    layoutwords_kit_screen()->history->revision = UINT32_MAX;
    layoutwords_kit_screen()->owner = 0;
    CHECK(test, layoutwords_kit_says(layoutwords_kit_show(), "revision 4294967295"));
    CHECK_EQ_U64(test, strlen(layoutwords_kit_show()), FULLEST_SHOW);
}

static void t_the_mark_names_the_person(ctest_t *test) {
    char bytes[LITTLE];
    core_buf_t text;
    CHECK(test, core_buf_init(&text, bytes, sizeof bytes));
    CHECK(test, !layoutwords_mark(core_str_from_cstr(""), &text));
    CHECK_EQ_STR(test, core_buf_cstr(&text), "");
    CHECK(test, layoutwords_mark(core_str_from_cstr("Ada"), &text));
    CHECK_EQ_STR(test, core_buf_cstr(&text), "moved by an agent, for Ada");
}

CTEST_SUITE("layoutwords_text",
            {"the_screen_as_text", t_the_screen_as_text},
            {"all_open_none_closed", t_all_open_none_closed},
            {"every_example_is_a_good_line", t_every_example_is_a_good_line},
            {"the_new_screen_in_words", t_the_new_screen_in_words},
            {"each_refusal_has_its_words", t_each_refusal_has_its_words},
            {"the_fullest_screen_fits", t_the_fullest_screen_fits},
            {"open_panels_without_a_row_fit_too", t_open_panels_without_a_row_fit_too},
            {"the_mark_names_the_person", t_the_mark_names_the_person})
