#include "lib/view/screensheet/tests/sheet_model.h"

#include <string.h>

#include "lib/view/screenline/screenreason.h"
#include "lib/view/screensheet/tests/sheet_kit.h"

typedef struct paper_step {
    sheet_model_sheet *sheet;
    sheet_model_sheet old;
    sheet_model_list base;
    sheet_model_list page;
    bool is_free;
} paper_step;

static char g_paper_names[SHEET_MODEL_ITEMS][8];
static char g_paper_number[4];
static paper_step g_paper;

void sheet_model_begin(void) {
    size_t count = 0;
    for (size_t index = 0; count < SHEET_MODEL_ITEMS; index++) {
        const char *name = sheet_kit_block(index);
        size_t place = count;
        if (name[0] == 'w' || name[0] == 'z') continue;
        while (place > 0 && strcmp(g_paper_names[place - 1], name) > 0) {
            (void)strcpy(g_paper_names[place], g_paper_names[place - 1]);
            place--;
        }
        (void)strcpy(g_paper_names[place], name);
        count++;
    }
}

const char *sheet_model_name(uint8_t item) {
    return g_paper_names[item];
}

const char *sheet_model_value(uint8_t key, uint8_t value) {
    static const char digits[] = "0123456789";
    if (value == 0) return "standard";
    if (key == 1) return value % 2 == 0 ? "always" : "line";
    size_t place = 0;
    if (value > 9) g_paper_number[place++] = digits[value / 10];
    g_paper_number[place++] = digits[value % 10];
    g_paper_number[place] = '\0';
    return g_paper_number;
}

const char *sheet_model_width(uint8_t width) {
    static const char *const widths[] = {"standard", "full", "half", "third"};
    return widths[width];
}

const char *sheet_model_title(uint8_t title) {
    return title == 1 ? "Bar" : "Friday at the bar";
}

static uint8_t paper_find(const sheet_model_list *list, uint8_t name) {
    uint8_t place = 0;
    while (place < list->count && list->names[place] != name) place++;
    return place;
}

bool sheet_model_has(const sheet_model_list *list, uint8_t name) {
    return paper_find(list, name) < list->count;
}

void sheet_model_put(sheet_model_list *list, uint8_t place, uint8_t name) {
    for (uint8_t index = list->count; index > place; index--) {
        list->names[index] = list->names[index - 1];
        list->fresh[index] = list->fresh[index - 1];
    }
    list->names[place] = name;
    list->fresh[place] = false;
    list->count++;
}

void sheet_model_take(sheet_model_list *list, uint8_t name) {
    uint8_t place = paper_find(list, name);
    if (place == list->count) return;
    list->count--;
    for (uint8_t index = place; index < list->count; index++) {
        list->names[index] = list->names[index + 1];
        list->fresh[index] = list->fresh[index + 1];
    }
}

static uint8_t paper_behind(const sheet_model_list *from, uint8_t name, const sheet_model_list *into) {
    uint8_t place = 0;
    for (uint8_t index = 0; index < from->count && from->names[index] != name; index++) {
        uint8_t found = paper_find(into, from->names[index]);
        if (found < into->count) place = (found + 1) & UINT8_MAX;
    }
    return place;
}

static void paper_show(sheet_model_list *page, uint8_t place, uint8_t name, bool is_fresh) {
    if (page->count == SHEET_MODEL_SHOWN) {
        page->over++;
        return;
    }
    sheet_model_put(page, place, name);
    page->fresh[place] = is_fresh;
}

static void paper_lay(const sheet_model_world *world, const sheet_model_list *base, const sheet_model_sheet *sheet, sheet_model_list *page) {
    bool is_free = world->kind != SHEET_MODEL_STANDARD && base->count == 0 && (sheet == &world->club || world->kind == SHEET_MODEL_OWN);
    memset(page, 0, sizeof *page);
    for (uint8_t index = 0; sheet->has_order && index < sheet->order.count; index++) {
        uint8_t name = sheet->order.names[index];
        bool is_chosen = is_free || sheet->added[name] || sheet_model_has(base, name);
        if (is_chosen && !world->gone[name] && !sheet->closed[name]) paper_show(page, page->count, name, false);
    }
    for (uint8_t index = 0; index < base->count; index++) {
        uint8_t name = base->names[index];
        if (world->gone[name] || sheet->closed[name] || sheet_model_has(page, name)) continue;
        paper_show(page, paper_behind(base, name, page), name, sheet->has_order);
    }
    for (uint8_t name = 0; name < SHEET_MODEL_ITEMS; name++) {
        if (!sheet->added[name] || world->gone[name] || sheet->closed[name] || sheet_model_has(page, name)) continue;
        paper_show(page, page->count, name, false);
    }
}

void sheet_model_lay(const sheet_model_world *world, sheet_model_list *base, sheet_model_list *page) {
    static sheet_model_list compiled;
    memset(&compiled, 0, sizeof compiled);
    for (uint8_t index = 0; world->kind == SHEET_MODEL_STANDARD && index < world->compiled.count; index++) {
        if (!world->gone[world->compiled.names[index]]) paper_show(&compiled, compiled.count, world->compiled.names[index], false);
    }
    *base = compiled;
    if (world->is_owner) paper_lay(world, base, &world->club, page);
    if (world->is_owner) return;
    if (world->kind != SHEET_MODEL_OWN) paper_lay(world, &compiled, &world->club, base);
    paper_lay(world, base, &world->own, page);
}

static void paper_head(core_buf_t *text, const char *word) {
    if (core_buf_len(text) > 0) core_buf_put_char(text, '\n');
    core_buf_put_str(text, core_str_from_cstr(word));
}

static void paper_word(core_buf_t *text, const char *word) {
    core_buf_put_char(text, ' ');
    core_buf_put_str(text, core_str_from_cstr(word));
}

static void paper_marks(core_buf_t *text, const char *word, const bool *marks) {
    bool is_first = true;
    for (uint8_t name = 0; name < SHEET_MODEL_ITEMS; name++) {
        if (!marks[name]) continue;
        if (is_first) paper_head(text, word);
        is_first = false;
        paper_word(text, sheet_model_name(name));
    }
}

static void paper_settings(core_buf_t *text, const sheet_model_sheet *sheet) {
    static const char *const keys[] = {"rows", "show"};
    for (uint8_t line = 0; line < 3 * SHEET_MODEL_ITEMS; line++) {
        bool is_size = line >= 2 * SHEET_MODEL_ITEMS;
        uint8_t name = (is_size ? line - 2 * SHEET_MODEL_ITEMS : line / 2) & UINT8_MAX;
        uint8_t value = is_size ? sheet->sizes[name] : sheet->values[line % 2][name];
        if (value == 0) continue;
        paper_head(text, is_size ? "size" : "set");
        paper_word(text, sheet_model_name(name));
        if (!is_size) paper_word(text, keys[line % 2]);
        paper_word(text, is_size ? sheet_model_width(value) : sheet_model_value(line % 2 == 0 ? 0 : 1, value));
    }
}

void sheet_model_write(const sheet_model_sheet *sheet, char *into) {
    core_buf_t text;
    (void)core_buf_init(&text, into, SHEET_MODEL_TEXT);
    if (sheet->title > 0) {
        paper_head(&text, "title");
        paper_word(&text, sheet_model_title(sheet->title));
    }
    if (sheet->has_order) paper_head(&text, "order");
    for (uint8_t index = 0; sheet->has_order && index < sheet->order.count; index++) paper_word(&text, sheet_model_name(sheet->order.names[index]));
    paper_marks(&text, "closed", sheet->closed);
    paper_marks(&text, "added", sheet->added);
    paper_settings(&text, sheet);
    if (sheet->has_later) paper_head(&text, "glow a  odd");
}

static uint32_t paper_marked(const bool *marks) {
    uint32_t count = 0;
    for (uint8_t name = 0; name < SHEET_MODEL_ITEMS; name++) count += marks[name] ? 1 : 0;
    return count;
}

static uint16_t paper_stand(const sheet_model_line *line) {
    uint8_t place = line->side == SHEET_MODEL_TOP ? 0 : g_paper.page.count;
    if (line->side != SHEET_MODEL_NOWHERE && line->target != SHEET_MODEL_PAGE) {
        place = paper_find(&g_paper.page, line->target);
        if (line->side == SHEET_MODEL_BOTTOM) place++;
    }
    if (!sheet_model_has(&g_paper.page, line->name)) sheet_model_put(&g_paper.page, place, line->name);
    g_paper.sheet->order = g_paper.page;
    g_paper.sheet->has_order = true;
    return 0;
}

static bool paper_no_target(const sheet_model_line *line) {
    if (line->side == SHEET_MODEL_NOWHERE || line->target == SHEET_MODEL_PAGE) return false;
    return !sheet_model_has(&g_paper.page, line->target);
}

static uint16_t paper_add(const sheet_model_world *world, const sheet_model_line *line) {
    sheet_model_sheet *sheet = g_paper.sheet;
    bool was_closed = sheet->closed[line->name];
    bool has_place = line->side != SHEET_MODEL_NOWHERE;
    if (sheet_model_has(&g_paper.page, line->name)) return has_place ? SCREENREASON_ALREADY : paper_stand(line);
    if (world->gone[line->name]) {
        if (!has_place) sheet->closed[line->name] = false;
        return was_closed && !has_place ? 0 : SCREENREASON_NO_BLOCK;
    }
    if (paper_no_target(line)) return SCREENREASON_TARGET;
    if (g_paper.page.count >= world->most) return SCREENREASON_FULL;
    sheet->closed[line->name] = false;
    if (sheet_model_has(&g_paper.base, line->name)) return has_place ? paper_stand(line) : 0;
    if (!sheet->added[line->name] && paper_marked(sheet->added) == 12) return SCREENREASON_ADDED;
    sheet->added[line->name] = true;
    return paper_stand(line);
}

static uint16_t paper_close(uint8_t name) {
    sheet_model_sheet *sheet = g_paper.sheet;
    bool is_there = sheet->added[name] || (sheet->has_order && sheet_model_has(&sheet->order, name));
    if (!is_there && !sheet_model_has(&g_paper.page, name)) return SCREENREASON_NOT_SHOWN;
    sheet->added[name] = false;
    sheet_model_take(&sheet->order, name);
    sheet_model_take(&g_paper.old.order, name);
    if (!sheet_model_has(&g_paper.base, name)) return 0;
    if (paper_marked(sheet->closed) == 40) return SCREENREASON_CLOSED;
    sheet->closed[name] = true;
    return 0;
}

static uint16_t paper_value(const sheet_model_line *line) {
    sheet_model_sheet *sheet = g_paper.sheet;
    bool is_set = line->word == SHEET_MODEL_SET;
    uint8_t *value = is_set ? &sheet->values[line->key][line->name] : &sheet->sizes[line->name];
    uint32_t count = 0;
    bool takes_back = *value > 0 && line->value == 0;
    if (!takes_back && !sheet_model_has(&g_paper.page, line->name)) return SCREENREASON_NOT_SHOWN;
    for (uint8_t name = 0; name < SHEET_MODEL_ITEMS; name++) {
        if (is_set) count += (sheet->values[0][name] > 0 ? 1 : 0) + (sheet->values[1][name] > 0 ? 1 : 0);
        if (!is_set) count += sheet->sizes[name] > 0 ? 1 : 0;
    }
    if (line->value > 0 && *value == 0 && count == (is_set ? 32 : 40)) return is_set ? SCREENREASON_SETS : SCREENREASON_SIZES;
    *value = line->value;
    return 0;
}

static uint16_t paper_move(const sheet_model_line *line) {
    if (!sheet_model_has(&g_paper.page, line->name)) return SCREENREASON_NOT_SHOWN;
    if (paper_no_target(line)) return SCREENREASON_TARGET;
    if (line->name == line->target) return SCREENREASON_SAME;
    sheet_model_take(&g_paper.page, line->name);
    return paper_stand(line);
}

static uint16_t paper_do(const sheet_model_world *world, const sheet_model_line *line) {
    if (line->word == SHEET_MODEL_MOVE) return paper_move(line);
    if (line->word == SHEET_MODEL_ADD) return paper_add(world, line);
    if (line->word == SHEET_MODEL_CLOSE) return paper_close(line->name);
    if (line->word == SHEET_MODEL_SET || line->word == SHEET_MODEL_SIZE) return paper_value(line);
    if (line->word == SHEET_MODEL_TITLE) {
        if (g_paper.is_free) g_paper.sheet->title = line->value;
        return g_paper.is_free ? 0 : SCREENREASON_CLUB_TITLE;
    }
    if (g_paper.is_free || !g_paper.sheet->has_order) return SCREENREASON_SAME;
    g_paper.sheet->has_order = false;
    return 0;
}

static bool paper_stays_out(const sheet_model_line *line, uint8_t name) {
    bool is_placed = line->word == SHEET_MODEL_MOVE || line->word == SHEET_MODEL_ADD;
    if (is_placed && (name == line->name || (line->side != SHEET_MODEL_NOWHERE && name == line->target))) return false;
    return g_paper.old.has_order && !sheet_model_has(&g_paper.old.order, name);
}

static void paper_order(const sheet_model_line *line, uint8_t tightness) {
    sheet_model_sheet *sheet = g_paper.sheet;
    const sheet_model_list *old = &g_paper.old.order;
    memset(&sheet->order, 0, sizeof sheet->order);
    for (uint8_t index = 0; index < g_paper.page.count; index++) {
        uint8_t name = g_paper.page.names[index];
        if (g_paper.is_free) sheet->added[name] = true;
        if (tightness == 0 || !paper_stays_out(line, name)) sheet_model_put(&sheet->order, sheet->order.count, name);
    }
    uint8_t shown = tightness == 0 ? sheet->order.count : g_paper.page.count;
    for (uint8_t index = 0; g_paper.old.has_order && index < old->count; index++) {
        uint8_t name = old->names[index];
        if (sheet_model_has(&g_paper.page, name)) continue;
        if (tightness == 2) sheet->added[name] = false;
        if (tightness < 2 && shown < SHEET_MODEL_SHOWN) sheet_model_put(&sheet->order, paper_behind(old, name, &sheet->order), name);
        shown++;
    }
    sheet->has_order = sheet->order.count > 0;
}

static bool paper_fits(const sheet_model_world *world, const sheet_model_line *line, bool is_over, char *text) {
    bool writes = g_paper.is_free || g_paper.sheet->has_order;
    for (uint8_t tightness = is_over ? 1 : 0; tightness < 3; tightness++) {
        if (writes) paper_order(line, tightness);
        sheet_model_write(g_paper.sheet, text);
        if (strlen(text) <= world->sheet_max) return true;
    }
    return false;
}

static uint16_t paper_begin_again(const char *present, char *text) {
    text[0] = '\0';
    if (g_paper.is_free) return SCREENREASON_EMPTY;
    memset(g_paper.sheet, 0, sizeof *g_paper.sheet);
    return present[0] == '\0' ? SCREENREASON_SAME : 0;
}

uint16_t sheet_model_apply(sheet_model_world *world, const sheet_model_line *line, const char *present, char *text) {
    g_paper.sheet = world->is_owner ? &world->club : &world->own;
    g_paper.old = *g_paper.sheet;
    g_paper.is_free = world->kind == SHEET_MODEL_OWN || (world->is_owner && world->kind == SHEET_MODEL_CLUB);
    if (line->word == SHEET_MODEL_AGAIN) return paper_begin_again(present, text);
    sheet_model_lay(world, &g_paper.base, &g_paper.page);
    bool was_empty = g_paper.page.count == 0;
    uint16_t reason = paper_do(world, line);
    if (reason != 0) return reason;
    sheet_model_lay(world, &g_paper.base, &g_paper.page);
    bool is_empty = g_paper.page.count == 0;
    bool is_over = g_paper.page.count + g_paper.page.over > world->most;
    if (is_empty && !was_empty) return SCREENREASON_EMPTY;
    if (is_over) reason = SCREENREASON_FULL;
    if (is_empty) reason = SCREENREASON_EMPTY;
    if (line->word == SHEET_MODEL_CLOSE) reason = 0;
    if (!paper_fits(world, line, is_over, text)) return reason != 0 ? reason : SCREENREASON_SHEET;
    if (strcmp(text, present) == 0) return SCREENREASON_SAME;
    return strlen(text) < strlen(present) ? 0 : reason;
}
