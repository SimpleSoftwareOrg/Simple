#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lib/view/screensheet/screensheet.h"

enum { APPLY_TEXT = 400, APPLY_LINE = 64, APPLY_STEPS = 8, APPLY_BLOCKS = 8 };

typedef struct apply_stage {
    screenblock_table blocks;
    screenblock_page page;
    screensheet_asked asked;
    char present[APPLY_TEXT];
    char before[APPLY_TEXT];
    char out[APPLY_TEXT];
    char kept[APPLY_TEXT];
} apply_stage;

static const char *const apply_names[APPLY_BLOCKS] = {"a", "b", "c", "d", "e", "f", "g", "h"};
static const screenblock_setting apply_settings[] = {{.key = "rows", .least = 3, .most = 40, .step = 1, .kind = SCREENBLOCK_NUMBER}};
static screenblock_row g_apply_rows[APPLY_BLOCKS];
static apply_stage g_apply;
static screensheet_room g_apply_room;
static screensheet g_apply_club;

static void apply_hold(bool holds) {
    if (!holds) abort();
}

static void apply_set_blocks(size_t missing) {
    size_t count = 0;
    for (size_t index = 0; index < APPLY_BLOCKS; index++) {
        if (missing != 0 && index == missing) continue;
        g_apply_rows[count] = (screenblock_row){.name = apply_names[index], .settings = apply_settings, .setting_count = 1};
        count++;
    }
    g_apply.blocks = (screenblock_table){.rows = g_apply_rows, .row_count = count};
}

static void apply_set_stage(uint8_t choice) {
    static const screenline_limits limits = {96, 16, 1552, 0};
    memset(&g_apply, 0, sizeof g_apply);
    apply_set_blocks(0);
    g_apply.page = (screenblock_page){.name = "tonight", .sheet = choice % 2 == 0 ? "order a b c" : NULL, .most = 2 + choice % 7};
    g_apply.asked = (screensheet_asked){.blocks = &g_apply.blocks, .page = &g_apply.page, .limits = &limits, .sheet_max = APPLY_TEXT - 1};
    if (choice % 3 == 0) g_apply.asked.club = &g_apply_club;
}

static core_str_t apply_spell_line(const uint8_t *data, char *line) {
    static const char *const heads[] = {"move ", "add ", "close ", "set ", "size ", "add ", "title ", "set . order standard", "standard"};
    static const char *const tails[] = {" top .", " bottom a", "", " rows 9", " half", "", "", "", ""};
    size_t kind = data[0] % (sizeof heads / sizeof heads[0]);
    bool takes_back = data[1] >= 128 && (kind == 3 || kind == 4);
    (void)strcpy(line, heads[kind]);
    if (kind < 7) (void)strcat(line, apply_names[data[1] % APPLY_BLOCKS]);
    (void)strcat(line, takes_back ? (kind == 3 ? " rows standard" : " standard") : tails[kind]);
    return core_str_from_cstr(line);
}

static bool apply_once(core_str_t instruction) {
    char sentence[256];
    core_buf_t text;
    core_buf_t said;
    apply_hold(core_buf_init(&g_apply_room.sheet.kept, g_apply.kept, 64) && core_buf_init(&said, sentence, sizeof sentence));
    apply_hold(core_buf_init(&text, g_apply.out, g_apply.asked.sheet_max + 1));
    bool is_done = screensheet_apply(&g_apply.asked, instruction, &g_apply_room, &text);
    apply_hold(is_done == (g_apply_room.fault.reason == SCREENREASON_NONE));
    apply_hold(is_done || (core_buf_len(&text) == 0 && screensheet_says(&g_apply_room.fault, &said)));
    return is_done;
}

static bool apply_has_added(const screensheet *sheet, core_str_t name) {
    for (uint8_t index = 0; index < sheet->added_count; index++) {
        if (core_str_eq(screensheet_name_text(&sheet->added[index]), name)) return true;
    }
    return false;
}

static void apply_result_holds(const char *line, const char *named) {
    static screensheet was;
    static screensheet now;
    static char kept[2][APPLY_TEXT];
    core_str_t text = core_str_from_cstr(g_apply.out);
    apply_hold(core_buf_init(&was.kept, kept[0], APPLY_TEXT) && core_buf_init(&now.kept, kept[1], APPLY_TEXT));
    apply_hold(screensheet_read(&now, text, g_apply.asked.sheet_max) && !core_str_eq(text, g_apply.asked.present));
    if (strcmp(line, "standard") == 0) return;
    apply_hold(screensheet_read(&was, g_apply.asked.present, g_apply.asked.sheet_max));
    for (uint8_t index = 0; index < was.added_count; index++) {
        core_str_t name = screensheet_name_text(&was.added[index]);
        apply_hold(core_str_eq(name, core_str_from_cstr(named)) || apply_has_added(&now, name));
    }
}

static void apply_step(const uint8_t *data) {
    char line[APPLY_LINE];
    size_t room = g_apply.asked.present.len + data[2] % 32;
    apply_set_blocks(data[2] / 32);
    g_apply.asked.sheet_max = room < APPLY_TEXT ? room : APPLY_TEXT - 1;
    if (!apply_once(apply_spell_line(data, line))) return;
    apply_result_holds(line, apply_names[data[1] % APPLY_BLOCKS]);
    (void)strcpy(g_apply.before, g_apply.present);
    (void)strcpy(g_apply.present, g_apply.out);
    core_str_t before = core_str_from_cstr(g_apply.before);
    g_apply.asked.present = core_str_from_cstr(g_apply.present);
    g_apply.asked.before = &before;
    apply_hold(apply_once(core_str_from_cstr("undo")) == (before.len <= g_apply.asked.sheet_max));
    g_apply.asked.before = NULL;
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    size_t place = 1;
    if (size < 5) return 0;
    apply_set_stage(data[0]);
    bool has_text = data[0] >= 192;
    for (; has_text && place < size && data[place] != 0 && place < APPLY_TEXT; place++) g_apply.present[place - 1] = (char)data[place];
    g_apply.asked.present = core_str_from_cstr(g_apply.present);
    if (has_text) place++;
    for (size_t step = 0; step < APPLY_STEPS && place + 2 < size; step++) {
        apply_step(&data[place]);
        place += 3;
    }
    return 0;
}
