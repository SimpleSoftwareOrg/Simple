#include <string.h>

#include "lib/view/layoutsheet/tests/layoutsheet_kit.h"

enum { TEXT_BYTES = LAYOUTSHEET_KIT_SHEET + 1, EDIT_BYTES = 4, CUT_FROM = 128, CUT_MOST = 12, KEEP_ONE_IN = 8 };

typedef struct walk_text {
    char bytes[TEXT_BYTES];
    size_t length;
} walk_text;

typedef struct walk_state {
    core_str_t others;
    uint32_t settings;
    bool there;
    uint8_t reserved[3];
} walk_state;

static const char start[] =
    "layout left(280:tabs(items,agents));bottom(-220:tabs(log,log_2));tabs(runs,alarms*)\n"
    "set cost range week\nset log_2 holds 208\nnote alarms a line of tomorrow";

static const char *const pieces[] = {
    "\nset cost range month", "\nset cost unit 7",      "\nset cost colour red",  "\nset log holds 9",
    "\nset log_3 holds 10",   "\nset old range day",    "\nset runs age 3",       "\nlayout tabs(runs)",
    "\nnote b",               "\n",                     "layout ",                ",old",
    ",cost",                  "old",                    "log_2",                  "set ",
    "",                       "",                       "",                       ",",
    ")",                      "*",                      " ",                      "2",
    "\ndrop cost range",
};

static const char *const lines[] = {
    "add cost",               "close runs",             "open log",               "add old",
    "close log_2",            "add log_7",              "side left fold",         "set cost range day",
    "set cost unit 12",       "set log holds 77",       "set log_2 holds 5",      "set old range day",
    "set cost range year",    "set runs age 4",         "",                       "drop cost range",
    "drop log_2 holds",       "drop cost colour",       "drop runs age",          "drop old range",
};

enum { PIECES = sizeof pieces / sizeof pieces[0], LINES = sizeof lines / sizeof lines[0], FIRST_SET_LINE = 7, FIRST_DROP_LINE = 15, DROP_BYTES = 64 };

static walk_text g_before;
static walk_text g_now;
static layoutsheet g_sheet;
static char g_after[TEXT_BYTES];
static char g_again[TEXT_BYTES];

static core_str_t text_of(const walk_text *text) {
    return (core_str_t){.ptr = text->bytes, .len = text->length};
}

static bool is_empty(const layoutsheet *sheet) {
    return sheet->tree.node_count == 0 && sheet->setting_count == 0 && sheet->others.len == 0;
}

static bool read_and_write(core_str_t text, char *bytes, layoutsheet_fault *fault) {
    core_buf_t after;
    *fault = layoutsheet_read(&g_sheet, &layoutsheet_kit_rules, text);
    if (!core_buf_init(&after, bytes, TEXT_BYTES)) return false;
    if (fault->reason != LAYOUTSHEET_OK) return is_empty(&g_sheet);
    return layoutsheet_write(&g_sheet, &layoutsheet_kit_rules, &after).reason == LAYOUTSHEET_OK;
}

bool layoutsheet_kit_reads_back(core_str_t text) {
    layoutsheet_fault fault;
    if (!read_and_write(text, g_again, &fault)) return false;
    if (fault.reason != LAYOUTSHEET_OK) return true;
    if (g_sheet.gone_count == 0) return core_str_eq(text, core_str_from_cstr(g_again));
    memcpy(g_after, g_again, sizeof g_after);
    return read_and_write(core_str_from_cstr(g_after), g_again, &fault) && fault.reason == LAYOUTSHEET_OK && g_sheet.gone_count == 0 &&
           strcmp(g_after, g_again) == 0;
}

static void edit(walk_text *text, const uint8_t *data) {
    const char *piece = pieces[data[2] % PIECES];
    size_t place = (data[0] * (size_t)UINT8_MAX + data[1]) % (text->length + 1);
    size_t cut = data[3] < CUT_FROM ? 0 : data[3] % CUT_MOST;
    size_t added = strlen(piece);
    if (cut > text->length - place) cut = text->length - place;
    if (text->length - cut + added >= TEXT_BYTES) return;
    memmove(text->bytes + place + added, text->bytes + place + cut, text->length - place - cut);
    memcpy(text->bytes + place, piece, added);
    text->length = text->length - cut + added;
}

static bool try_edit(const uint8_t *data, layoutsheet_walked *walked) {
    layoutsheet_fault fault;
    g_before = g_now;
    edit(&g_now, data);
    if (!layoutsheet_kit_reads_back(text_of(&g_now))) return false;
    fault = layoutsheet_read(&g_sheet, &layoutsheet_kit_rules, text_of(&g_now));
    walked->sheets += fault.reason == LAYOUTSHEET_OK ? 1u : 0u;
    walked->with_gone += fault.reason == LAYOUTSHEET_OK && g_sheet.gone_count > 0 ? 1u : 0u;
    if (fault.reason != LAYOUTSHEET_OK && data[3] % KEEP_ONE_IN != 0) g_now = g_before;
    return true;
}

static bool names(const char *line, const layoutsheet_setting *setting) {
    char bytes[DROP_BYTES];
    core_buf_t words;
    if (!core_buf_init(&words, bytes, sizeof bytes)) return false;
    core_buf_put_str(&words, core_str_from_cstr("drop "));
    core_buf_put_str(&words, setting->panel);
    core_buf_put_char(&words, ' ');
    core_buf_put_str(&words, setting->name);
    return strcmp(bytes, line) == 0;
}

static bool sheet_has(const char *line) {
    for (uint32_t index = 0; index < g_sheet.setting_count; index++) {
        if (names(line, &g_sheet.settings[index])) return true;
    }
    return false;
}

static void count_line(uint32_t line, layoutsheet_walked *walked) {
    if (line >= FIRST_DROP_LINE) walked->drops++;
    else if (line >= FIRST_SET_LINE) walked->settings++;
    else walked->layouts++;
}

static walk_state look_before(uint32_t line) {
    bool read = layoutsheet_read(&g_sheet, &layoutsheet_kit_rules, text_of(&g_now)).reason == LAYOUTSHEET_OK;
    return (walk_state){.others = g_sheet.others, .settings = g_sheet.setting_count, .there = read && sheet_has(lines[line])};
}

static bool is_right_after(uint32_t line, const walk_state *before) {
    layoutsheet_fault fault = layoutsheet_read(&g_sheet, &layoutsheet_kit_rules, core_str_from_cstr(g_after));
    if (fault.reason != LAYOUTSHEET_OK || g_sheet.gone_count > 0 || !core_str_eq(before->others, g_sheet.others)) return false;
    if (line < FIRST_DROP_LINE) return true;
    return before->there && !sheet_has(lines[line]) && g_sheet.setting_count + 1 == before->settings;
}

static bool try_line(uint32_t line, layoutsheet_walked *walked) {
    layoutsheet_wish wish = {.sheet = text_of(&g_now), .line = core_str_from_cstr(lines[line])};
    walk_state before = look_before(line);
    core_buf_t after;
    if (!core_buf_init(&after, g_after, sizeof g_after)) return false;
    if (layoutsheet_change(&g_sheet, &layoutsheet_kit_rules, &wish, &after).reason != LAYOUTSHEET_OK) {
        walked->refused++;
        return !before.there && core_buf_len(&after) == 0 && is_empty(&g_sheet);
    }
    count_line(line, walked);
    if (!is_right_after(line, &before)) return false;
    g_now.length = strlen(g_after);
    memcpy(g_now.bytes, g_after, sizeof g_after);
    return layoutsheet_kit_reads_back(text_of(&g_now));
}

bool layoutsheet_kit_walk(const uint8_t *data, size_t size, layoutsheet_walked *walked) {
    memcpy(g_now.bytes, start, sizeof start);
    g_now.length = strlen(start);
    for (size_t place = 0; place + EDIT_BYTES <= size; place += EDIT_BYTES) {
        const uint8_t *step = data + place;
        if (!(step[0] % 2 == 0 ? try_edit(step, walked) : try_line(step[1] % LINES, walked))) return false;
    }
    return true;
}
