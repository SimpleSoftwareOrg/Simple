#include <stddef.h>
#include <string.h>

#include "lib/view/screensheet/src/screensheet_internal.h"

typedef uint16_t (*screensheet_step)(screensheet_work *work);

static const screensheet_step screensheet_steps[] = {
    [SCREENLINE_MOVE] = screensheet_move,
    [SCREENLINE_ADD] = screensheet_add,
    [SCREENLINE_CLOSE] = screensheet_close,
    [SCREENLINE_SET] = screensheet_change_set,
    [SCREENLINE_SIZE] = screensheet_change_size,
    [SCREENLINE_TITLE] = screensheet_change_title,
};

uint16_t screensheet_refuse_count(screensheet_work *work, uint16_t reason, uint16_t most) {
    work->room->fault.most = most;
    return reason;
}

uint16_t screensheet_most(const screenblock_page *page) {
    return page->most < SCREENSHEET_NAMES ? page->most : SCREENSHEET_NAMES;
}

static size_t screensheet_longest(const screensheet_asked *asked) {
    return asked->sheet_max < SCREENSHEET_TEXT_MOST ? asked->sheet_max : SCREENSHEET_TEXT_MOST;
}

static void screensheet_lay_own(screensheet_work *work) {
    const screensheet_asked *asked = work->asked;
    screensheet_stand stand = {.blocks = asked->blocks, .page = asked->page, .club = asked->club, .own = &work->room->sheet};
    screensheet_lay(&stand, &work->room->laid);
}

static bool screensheet_chosen_are_added(screensheet_work *work) {
    const screensheet_laid *laid = &work->room->laid;
    screensheet *sheet = &work->room->sheet;
    for (uint8_t index = 0; index < laid->shown.count; index++) {
        core_str_t name = screensheet_name_text(&laid->shown.names[index]);
        if (screensheet_find(laid->base.names, laid->base.count, name) < laid->base.count) continue;
        if (!screensheet_insert_sorted(sheet->added, &sheet->added_count, SCREENSHEET_BLOCKS, name)) return false;
    }
    return true;
}

uint16_t screensheet_settle(screensheet_work *work) {
    const screensheet_shown *shown = &work->room->laid.shown;
    uint16_t most = screensheet_most(work->asked->page);
    screensheet_lay_own(work);
    if (shown->count == 0) return SCREENREASON_EMPTY;
    bool closes = work->line->word == SCREENLINE_CLOSE;
    if (!closes && shown->count + shown->over > most) return screensheet_refuse_count(work, SCREENREASON_FULL, most);
    bool is_free = screensheet_free_page(work->asked->page, work->asked->club);
    if (is_free || work->room->sheet.has_order != 0) screensheet_order_is(&work->room->sheet, shown);
    if (screensheet_chosen_are_added(work)) return SCREENREASON_NONE;
    return screensheet_refuse_count(work, SCREENREASON_ADDED, SCREENSHEET_BLOCKS);
}

static uint16_t screensheet_change(screensheet_work *work) {
    screensheet *sheet = &work->room->sheet;
    bool is_read = screensheet_read(sheet, work->asked->present, screensheet_longest(work->asked));
    if (!is_read || sheet->kept_over != 0) return SCREENREASON_NEWER;
    if (work->line->word < SCREENLINE_MOVE || work->line->word > SCREENLINE_TITLE) {
        return SCREENREASON_WORD;
    }
    screensheet_lay_own(work);
    uint16_t reason = screensheet_steps[work->line->word](work);
    return reason != SCREENREASON_NONE ? reason : screensheet_settle(work);
}

static uint16_t screensheet_give(const screensheet_work *work, core_buf_t *text) {
    size_t start = core_buf_len(text);
    if (!screensheet_write(&work->room->sheet, screensheet_longest(work->asked), text)) return SCREENREASON_SHEET;
    core_str_t all = core_buf_str(text);
    core_str_t written = {all.ptr + start, all.len - start};
    if (!core_str_eq(written, work->asked->present)) return SCREENREASON_NONE;
    core_buf_truncate(text, start);
    return SCREENREASON_SAME;
}

static uint16_t screensheet_undo(const screensheet_asked *asked, core_buf_t *text) {
    size_t start = core_buf_len(text);
    if (asked->before == NULL) return SCREENREASON_NO_UNDO;
    if (asked->before->len > screensheet_longest(asked) || core_buf_overflow(text)) return SCREENREASON_SHEET;
    core_buf_put_str(text, *asked->before);
    if (!core_buf_overflow(text)) return SCREENREASON_NONE;
    core_buf_truncate(text, start);
    return SCREENREASON_SHEET;
}

static uint16_t screensheet_follow(const screensheet_asked *asked) {
    if (screensheet_free_page(asked->page, asked->club)) return SCREENREASON_EMPTY;
    return asked->present.len == 0 ? SCREENREASON_SAME : SCREENREASON_NONE;
}

static uint16_t screensheet_run(screensheet_work *work, core_buf_t *text) {
    if (work->line->word == SCREENLINE_UNDO) return screensheet_undo(work->asked, text);
    if (work->line->word == SCREENLINE_STANDARD) return screensheet_follow(work->asked);
    uint16_t reason = screensheet_change(work);
    return reason != SCREENREASON_NONE ? reason : screensheet_give(work, text);
}

static core_str_t screensheet_first_word(core_str_t instruction) {
    core_str_t word = instruction;
    core_str_t rest = {NULL, 0};
    (void)core_str_split_once(instruction, core_str_from_cstr(" "), &word, &rest);
    return word;
}

bool screensheet_apply(const screensheet_asked *asked, core_str_t instruction, screensheet_room *room, core_buf_t *text) {
    screenline line;
    screensheet_work work = {asked, &line, room};
    room->fault = (screensheet_fault){.most = asked->limits->line_max};
    uint16_t reason = screenline_read(asked->limits, instruction, &line);
    room->fault.name = reason == SCREENREASON_WORD ? line.words : line.name;
    room->fault.key = line.key;
    if (reason == SCREENREASON_NONE) {
        reason = screensheet_run(&work, text);
        if (reason == SCREENREASON_WORD) room->fault.name = screensheet_first_word(instruction);
    }
    room->fault.reason = reason;
    return room->fault.reason == SCREENREASON_NONE;
}
