#include <string.h>

#include "systems/screens/book/screens_ask/screens_club.h"

typedef struct example_screen {
    const char *name;
    const char *text;
    uint8_t kind;
    uint8_t reserved[7];
} example_screen;

enum { EXAMPLE_BLOCK = 1, EXAMPLE_PAGE = 2, ROW_NIGHT = 1, ROW_TIP = 2 };

static const example_screen examples[] = {
    {.kind = EXAMPLE_BLOCK, .name = "month", .text = "{\"name\":\"month\",\"title\":\"The month\"}"},
    {.kind = EXAMPLE_PAGE, .name = "nights", .text = "{\"name\":\"nights\",\"address\":\"/nights\",\"blocks\":[\"month\"]}"},
    {.kind = EXAMPLE_BLOCK, .name = "tips", .text = "{\"name\":\"tips\"}"},
};

static bool example_standard_at(uint8_t kind, uint32_t index, core_str_t *name, core_str_t *text) {
    uint32_t before = 0;
    for (size_t place = 0; place < sizeof examples / sizeof examples[0]; place++) {
        if (examples[place].kind != kind) continue;
        if (before < index) {
            before++;
            continue;
        }
        *name = core_str_from_cstr(examples[place].name);
        *text = core_str_from_cstr(examples[place].text);
        return true;
    }
    return false;
}

static bool example_standard(uint8_t kind, core_str_t name, core_str_t *text) {
    core_str_t found;
    for (uint32_t index = 0; example_standard_at(kind, index, &found, text); index++) {
        if (core_str_eq(found, name)) return true;
    }
    return false;
}

static bool example_holds(core_str_t text, const char *word) {
    size_t length = strlen(word);
    for (size_t place = 0; place + length <= text.len; place++) {
        if (memcmp(text.ptr + place, word, length) == 0) return true;
    }
    return false;
}

static bool example_goes_back(const screens_change *change, core_buf_t *why) {
    bool needed = example_holds(change->name, "needed") || example_holds(change->text, "all_gone");
    if (needed) core_buf_put_str(why, core_str_from_cstr("These pages need it: nights."));
    if (!needed && example_holds(change->name, "shared")) core_buf_put_str(why, core_str_from_cstr("It is gone from these pages: nights."));
    return !needed;
}

static bool example_check(const screens_change *change, core_buf_t *why) {
    if (change->back) return change->book != NULL && example_goes_back(change, why);
    if (!example_holds(change->text, "broken")) return true;
    core_buf_put_str(why, change->name);
    core_buf_put_str(why, core_str_from_cstr(".document.root: \"broken\" is no part."));
    return false;
}

static bool example_address(const screens_look *look, core_buf_t *out) {
    core_buf_put_str(out, core_str_from_cstr(look->kind == EXAMPLE_PAGE ? "/try/page/" : "/try/block/"));
    core_buf_put_str(out, look->name);
    core_buf_put_str(out, core_str_from_cstr("?try="));
    core_buf_put_u64(out, look->number);
    core_buf_put_str(out, core_str_from_cstr(" on "));
    core_buf_put_str(out, look->today);
    return look->book != NULL;
}

static const rows_field example_columns[] = {
    {.name = "title", .shape = ROW_NIGHT, .key = 1, .kind = ROWS_COLUMN_WORDS, .class = ROWS_CLASS_OPEN, .label = "Night"},
    {.name = "tip_cents", .shape = ROW_TIP, .key = 1, .kind = ROWS_COLUMN_MONEY, .class = ROWS_CLASS_OPEN, .fact = "One tip, in cents"},
    {.name = "source", .shape = ROW_TIP, .key = 2, .kind = ROWS_COLUMN_STATE, .class = ROWS_CLASS_OPEN, .states = "none cash card"},
};
static const rows_list example_lists[] = {{.name = "tips", .shape = ROW_TIP, .parent = ROW_NIGHT}};
static const rows_table example_table = {.columns = example_columns, .lists = example_lists, .shape = ROW_NIGHT, .column_count = 3, .list_count = 1};
static const char *const example_ranges[] = {"week", "month"};
static const screendoc_argument example_arguments[] = {
    {.name = "limit", .least = 1, .most = 9, .kind = SCREENDOC_ARGUMENT_NUMBER},
    {.name = "range", .choices = example_ranges, .choice_count = 2, .kind = SCREENDOC_ARGUMENT_CHOICE},
};
static const screendoc_read example_reads[] = {
    {.name = "nights.list", .table = &example_table, .says = "title", .arguments = example_arguments, .argument_count = 2}};
static const char *const example_takes[] = {"id"};
static const screendoc_at_once example_once = {
    .read = "nights.list", .list = "tips", .words = "source", .state = "tip_cents", .done = "none", .done_word = "Seen"};
static const screendoc_press example_presses[] = {
    {.name = "tips.give", .takes = example_takes, .take_count = 1, .says = "Gives a tip"},
    {.name = "tips.seen", .takes = example_takes, .word = "I have seen this", .at_once = &example_once, .take_count = 1}};
static const screendoc_parameter example_parameters[] = {{.name = "night", .kind = SCREENDOC_ARGUMENT_NIGHT}};
static const char *const example_links[] = {"site"};
static const screendoc_rules example_rules = {.reads = example_reads, .presses = example_presses, .parameters = example_parameters,
                                              .links = example_links, .read_count = 1, .press_count = 2, .parameter_count = 1,
                                              .link_count = 1, .moves = true};

const screens_club screens_of_the_club = {.check = example_check, .standard = example_standard, .standard_at = example_standard_at,
                                          .address = example_address, .rules = &example_rules};
