#include "lib/view/screensheet/tests/sheet_kit.h"

#include <stddef.h>
#include <string.h>

enum { KIT_LETTERS = 26, KIT_NUMBERED = 60, KIT_ROWS = KIT_LETTERS + KIT_NUMBERED, KIT_NAME = 8, KIT_SENTENCE = 512 };

static const char *const kit_choices[] = {"always", "line"};
static const char *const kit_pages[] = {"night"};
static const screenblock_setting kit_settings[] = {
    {.key = "rows", .least = 3, .most = 40, .step = 1, .kind = SCREENBLOCK_NUMBER},
    {.key = "show", .choices = kit_choices, .choice_count = 2, .kind = SCREENBLOCK_CHOICE},
    {.key = "shelf", .read = "library.shelves", .kind = SCREENBLOCK_FROM_READ},
    {.key = "span", .least = 10, .most = 50, .step = 20, .kind = SCREENBLOCK_NUMBER},
};

static const char kit_letters[] = "abcdefghijklmnopqrstuvwxyz";
static const char kit_digits[] = "0123456789";
static char g_kit_names[KIT_ROWS][KIT_NAME];
static screenblock_row g_kit_rows[KIT_ROWS];
static char g_kit_sheets[3][SHEET_KIT_TEXT];
static char g_kit_kept[3][SHEET_KIT_TEXT];
static char g_kit_out[SHEET_KIT_TEXT];
static char g_kit_said[KIT_SENTENCE];
static screensheet g_kit_club;
static screensheet g_kit_own;
static screensheet_laid g_kit_laid;
static screensheet_room g_kit_room;

static void kit_put_name(size_t index) {
    char *name = g_kit_names[index];
    memset(name, 0, KIT_NAME);
    if (index < KIT_LETTERS) {
        name[0] = kit_letters[index];
        return;
    }
    name[0] = 'n';
    name[1] = kit_digits[(index - KIT_LETTERS) / 10];
    name[2] = kit_digits[(index - KIT_LETTERS) % 10];
}

static screenblock_table kit_blocks(const char *without) {
    size_t count = 0;
    for (size_t index = 0; index < KIT_ROWS; index++) {
        kit_put_name(index);
        if (index < KIT_LETTERS && without != NULL && strchr(without, g_kit_names[index][0]) != NULL) continue;
        g_kit_rows[count] = (screenblock_row){.name = g_kit_names[index], .settings = kit_settings, .setting_count = 4, .reads = 1};
        if (g_kit_names[index][0] == 'w') g_kit_rows[count].setting_count = 0;
        if (g_kit_names[index][0] == 'z') {
            g_kit_rows[count].needs_place = "night";
            g_kit_rows[count].pages = kit_pages;
            g_kit_rows[count].page_count = 1;
        }
        count++;
    }
    return (screenblock_table){.rows = g_kit_rows, .row_count = count};
}

static const char *kit_with_newlines(const char *text, size_t slot) {
    char *into = g_kit_sheets[slot];
    if (text == NULL) return NULL;
    size_t length = strlen(text);
    if (length >= SHEET_KIT_TEXT) return NULL;
    memcpy(into, text, length + 1);
    for (char *end = strchr(into, ';'); end != NULL; end = strchr(end, ';')) *end = '\n';
    return into;
}

static const screensheet *kit_read_sheet(screensheet *sheet, const char *text, size_t slot) {
    const char *lines = kit_with_newlines(text, slot);
    if (lines == NULL) return NULL;
    (void)core_buf_init(&sheet->kept, g_kit_kept[slot], SHEET_KIT_TEXT);
    return screensheet_read(sheet, core_str_from_cstr(lines), SHEET_KIT_TEXT) ? sheet : NULL;
}

static const char *kit_compiled(const char *names) {
    static char sheet[SHEET_KIT_TEXT];
    core_buf_t text;
    if (names == NULL) return NULL;
    (void)core_buf_init(&text, sheet, sizeof sheet);
    core_buf_put_str(&text, core_str_from_cstr("order "));
    core_buf_put_str(&text, core_str_from_cstr(names));
    return core_buf_cstr(&text);
}

static const char *kit_put_shown(const screensheet_shown *shown) {
    core_buf_t text;
    (void)core_buf_init(&text, g_kit_out, sizeof g_kit_out);
    for (uint8_t index = 0; index < shown->count; index++) {
        if (index > 0) core_buf_put_char(&text, ' ');
        core_buf_put_str(&text, screensheet_name_text(&shown->names[index]));
        if (shown->is_new[index] != 0) core_buf_put_char(&text, '*');
    }
    return core_buf_cstr(&text);
}

const char *sheet_kit_shown(const sheet_kit_page *page) {
    screenblock_table table = kit_blocks(page->without);
    screenblock_page row = {.name = "tonight", .sheet = kit_compiled(page->compiled), .most = 40};
    screensheet_stand stand = {.blocks = &table, .page = &row};
    stand.club = kit_read_sheet(&g_kit_club, page->club, 0);
    stand.own = kit_read_sheet(&g_kit_own, page->own, 1);
    screensheet_lay(&stand, &g_kit_laid);
    return kit_put_shown(&g_kit_laid.shown);
}

static size_t kit_or_usual(size_t given, size_t usual) {
    return given == 0 ? usual : given;
}

uint16_t sheet_kit_apply(const sheet_kit_try *how) {
    static const screenline_limits limits = {96, 16, 1552, 0};
    core_buf_t text;
    core_buf_t said;
    screenblock_table table = kit_blocks(how->without);
    screenblock_page row = {.name = "tonight", .sheet = kit_compiled(how->compiled), .most = kit_or_usual(how->most, 12) & UINT16_MAX};
    core_str_t before = core_str_from_cstr(how->before == NULL ? "" : how->before);
    screensheet_asked asked = {.blocks = &table, .page = &row, .limits = &limits, .before = how->before == NULL ? NULL : &before};
    asked.club = how->is_own_page ? NULL : kit_read_sheet(&g_kit_club, how->club == NULL ? "" : how->club, 0);
    asked.present = core_str_from_cstr(kit_with_newlines(how->present, 1));
    asked.sheet_max = kit_or_usual(how->sheet_max, 1024);
    (void)core_buf_init(&g_kit_room.sheet.kept, g_kit_kept[2], kit_or_usual(how->kept_room, SHEET_KIT_TEXT));
    (void)core_buf_init(&text, g_kit_out, asked.sheet_max + 2 < sizeof g_kit_out ? asked.sheet_max + 2 : sizeof g_kit_out);
    (void)core_buf_init(&said, g_kit_said, sizeof g_kit_said);
    core_buf_put_char(&text, '>');
    bool done = screensheet_apply(&asked, core_str_from_cstr(how->instruction), &g_kit_room, &text);
    if (!done && !screensheet_says(&g_kit_room.fault, &said)) return UINT16_MAX;
    if (done != (g_kit_room.fault.reason == 0)) return UINT16_MAX;
    return g_kit_room.fault.reason;
}

const char *sheet_kit_block(size_t index) {
    if (index >= KIT_ROWS) return NULL;
    kit_put_name(index);
    return g_kit_names[index];
}

const char *sheet_kit_out(void) {
    return g_kit_out + 1;
}

const char *sheet_kit_sentence(void) {
    return g_kit_said;
}

const screensheet_room *sheet_kit_room(void) {
    return &g_kit_room;
}
