#include "lib/view/screenmerge/tests/merge_kit.h"

#include <string.h>

enum { KIT_TEXT = 1024, KIT_SHEET = 1024 };

static const char *const g_merge_choices[] = {"always", "line"};
static const screenblock_setting g_merge_settings[] = {
    {.key = "rows", .first = "5", .least = 3, .most = 40, .step = 1, .kind = SCREENBLOCK_NUMBER},
    {.key = "show", .first = "always", .choices = g_merge_choices, .choice_count = 2, .kind = SCREENBLOCK_CHOICE},
};

static const char g_merge_digits[] = "0123456789";
static char g_merge_names[MERGE_KIT_ROWS][4];
static screenblock_row g_merge_rows[MERGE_KIT_ROWS];
static screenmerge_page g_merge_page;
static screenmerge_menu g_merge_menu;
static screenmerge_room g_merge_room;

static bool merge_kit_sees(const void *person, const screenblock_need *need) {
    uint16_t without = 0;
    memcpy(&without, person, sizeof without);
    return need->terms[0].area != without;
}

static screenblock_table merge_kit_table(uint8_t reads) {
    for (size_t index = 0; index < MERGE_KIT_ROWS; index++) {
        g_merge_names[index][0] = 'b';
        g_merge_names[index][1] = g_merge_digits[index / 10];
        g_merge_names[index][2] = g_merge_digits[index % 10];
        g_merge_rows[index] = (screenblock_row){.name = g_merge_names[index], .settings = g_merge_settings, .setting_count = 2, .reads = reads};
        g_merge_rows[index].need = (screenblock_need){SCREENBLOCK_AREA, SCREENBLOCK_ALL, 1, 0, {{(uint16_t)(index + 1), SCREENBLOCK_SEE, 0}}};
    }
    return (screenblock_table){.rows = g_merge_rows, .row_count = MERGE_KIT_ROWS};
}

static bool merge_kit_run(const merge_kit_try *how, bool is_menu) {
    screenblock_table table = merge_kit_table(how->reads);
    screenblock_page page = {.name = "tonight", .title = "Tonight", .sheet = how->compiled, .most = how->most == 0 ? 12 : how->most};
    page.need = (screenblock_need){SCREENBLOCK_AREA, SCREENBLOCK_ALL, 1, 0, {{MERGE_KIT_PAGE_AREA, SCREENBLOCK_SEE, 0}}};
    screenmerge_input input = {.table = &table, .page = &page, .sheet_max = KIT_SHEET};
    input.club_sheet = core_str_from_cstr(how->club == NULL ? "" : how->club);
    input.asker = (screenmerge_asker){&how->without, how->nobody ? NULL : merge_kit_sees};
    if (is_menu) return screenmerge_names(&g_merge_menu, &input, &g_merge_room);
    return screenmerge_lay(&g_merge_page, &input, &g_merge_room);
}

static const char *merge_kit_put(core_buf_t *text, const screensheet_name *name) {
    if (core_buf_len(text) > 0) core_buf_put_char(text, ' ');
    core_buf_put_str(text, screensheet_name_text(name));
    return core_buf_cstr(text);
}

bool merge_kit_lay(const merge_kit_try *how) {
    return merge_kit_run(how, false);
}

bool merge_kit_menu(const merge_kit_try *how) {
    return merge_kit_run(how, true);
}

const screenmerge_page *merge_kit_page(void) {
    return &g_merge_page;
}

const char *merge_kit_names(void) {
    static char out[KIT_TEXT];
    core_buf_t text;
    (void)core_buf_init(&text, out, sizeof out);
    for (uint8_t index = 0; index < g_merge_page.count; index++) (void)merge_kit_put(&text, &g_merge_page.blocks[index].name);
    return core_buf_cstr(&text);
}

const char *merge_kit_left_out(void) {
    static char out[KIT_TEXT];
    core_buf_t text;
    (void)core_buf_init(&text, out, sizeof out);
    for (uint8_t index = 0; index < g_merge_page.left_out_count; index++) (void)merge_kit_put(&text, &g_merge_page.left_out[index]);
    return core_buf_cstr(&text);
}

const char *merge_kit_menu_names(void) {
    static char out[KIT_TEXT];
    core_buf_t text;
    (void)core_buf_init(&text, out, sizeof out);
    for (uint8_t index = 0; index < g_merge_menu.count; index++) (void)merge_kit_put(&text, &g_merge_menu.names[index]);
    return core_buf_cstr(&text);
}

const char *merge_kit_value(uint8_t block, uint8_t value) {
    static char out[KIT_TEXT];
    core_buf_t text;
    (void)core_buf_init(&text, out, sizeof out);
    core_buf_put_str(&text, g_merge_page.blocks[block].values[value].text);
    return core_buf_cstr(&text);
}
