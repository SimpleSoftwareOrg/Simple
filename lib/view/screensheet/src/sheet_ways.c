#include <string.h>

#include "lib/view/screensheet/src/screensheet_internal.h"

typedef enum screensheet_kind {
    SCREENSHEET_CLOSE_SHOWN = 0,
    SCREENSHEET_CLOSE_ADDED,
    SCREENSHEET_ADD_CLOSED,
    SCREENSHEET_FREE_SET,
    SCREENSHEET_FREE_SIZE,
    SCREENSHEET_MOVE_IT,
    SCREENSHEET_BEGIN_AGAIN,
    SCREENSHEET_TAKE_BACK
} screensheet_kind;

typedef struct screensheet_way {
    uint16_t reason;
    uint8_t kind;
    uint8_t words;
} screensheet_way;

typedef struct screensheet_trial {
    screenline line;
    screensheet_name name;
    screensheet_name key;
} screensheet_trial;

static const screensheet_way screensheet_plan[] = {
    {SCREENREASON_ALREADY, SCREENSHEET_MOVE_IT, SCREENSHEET_WAY_USUAL},
    {SCREENREASON_FULL, SCREENSHEET_CLOSE_SHOWN, SCREENSHEET_WAY_USUAL},
    {SCREENREASON_FULL, SCREENSHEET_BEGIN_AGAIN, SCREENSHEET_WAY_STANDARD},
    {SCREENREASON_SHEET, SCREENSHEET_FREE_SET, SCREENSHEET_WAY_USUAL},
    {SCREENREASON_SHEET, SCREENSHEET_FREE_SIZE, SCREENSHEET_WAY_USUAL},
    {SCREENREASON_SHEET, SCREENSHEET_CLOSE_SHOWN, SCREENSHEET_WAY_CLOSE},
    {SCREENREASON_SHEET, SCREENSHEET_CLOSE_ADDED, SCREENSHEET_WAY_CLOSE},
    {SCREENREASON_SHEET, SCREENSHEET_BEGIN_AGAIN, SCREENSHEET_WAY_STANDARD},
    {SCREENREASON_CLOSED, SCREENSHEET_ADD_CLOSED, SCREENSHEET_WAY_USUAL},
    {SCREENREASON_CLOSED, SCREENSHEET_BEGIN_AGAIN, SCREENSHEET_WAY_STANDARD},
    {SCREENREASON_ADDED, SCREENSHEET_CLOSE_ADDED, SCREENSHEET_WAY_USUAL},
    {SCREENREASON_ADDED, SCREENSHEET_BEGIN_AGAIN, SCREENSHEET_WAY_STANDARD},
    {SCREENREASON_SETS, SCREENSHEET_FREE_SET, SCREENSHEET_WAY_USUAL},
    {SCREENREASON_SIZES, SCREENSHEET_FREE_SIZE, SCREENSHEET_WAY_USUAL},
};

static bool screensheet_aim_at(screensheet_trial *trial, uint8_t word, const screensheet_name *name) {
    trial->name = *name;
    trial->line.word = word;
    trial->line.name = screensheet_name_text(&trial->name);
    trial->line.value = core_str_from_cstr("standard");
    return true;
}

static bool screensheet_aim_plain(const screenline *line, screensheet_kind kind, uint8_t index, screensheet_trial *trial) {
    if (kind == SCREENSHEET_MOVE_IT && index < 2) {
        trial->line.word = SCREENLINE_MOVE;
        trial->line.side = index == 0 ? SCREENLINE_TOP : SCREENLINE_BOTTOM;
        trial->line.name = line->name;
        trial->line.target = core_str_from_cstr(".");
        return true;
    }
    trial->line.word = kind == SCREENSHEET_BEGIN_AGAIN ? SCREENLINE_STANDARD : SCREENLINE_UNDO;
    return kind >= SCREENSHEET_BEGIN_AGAIN && index == 0;
}

static const screensheet_name *screensheet_aims(const screensheet_room *room, screensheet_kind kind, uint8_t *count) {
    *count = 0;
    if (kind == SCREENSHEET_CLOSE_SHOWN) {
        *count = room->laid.shown.count;
        return room->laid.shown.names;
    }
    if (kind == SCREENSHEET_CLOSE_ADDED) {
        *count = room->sheet.added_count;
        return room->sheet.added;
    }
    if (kind != SCREENSHEET_ADD_CLOSED) return NULL;
    *count = room->sheet.closed_count;
    return room->sheet.closed;
}

static bool screensheet_aim_set(const screensheet *sheet, uint8_t index, screensheet_trial *trial) {
    if (index >= sheet->set_count) return false;
    trial->key = sheet->sets[index].key;
    trial->line.key = screensheet_name_text(&trial->key);
    return screensheet_aim_at(trial, SCREENLINE_SET, &sheet->sets[index].block);
}

static bool screensheet_aim(const screensheet_work *work, screensheet_kind kind, uint8_t index, screensheet_trial *trial) {
    const screensheet *sheet = &work->room->sheet;
    uint8_t count = 0;
    const screensheet_name *names = screensheet_aims(work->room, kind, &count);
    uint8_t word = kind == SCREENSHEET_ADD_CLOSED ? SCREENLINE_ADD : SCREENLINE_CLOSE;
    if (names != NULL) return index < count && screensheet_aim_at(trial, word, &names[index]);
    if (kind == SCREENSHEET_FREE_SET) return screensheet_aim_set(sheet, index, trial);
    if (kind != SCREENSHEET_FREE_SIZE) return screensheet_aim_plain(work->line, kind, index, trial);
    return index < sheet->size_count && screensheet_aim_at(trial, SCREENLINE_SIZE, &sheet->sizes[index].block);
}

static bool screensheet_helps(const screensheet_work *work, const screenline *line, uint16_t reason, core_buf_t *text) {
    core_buf_t before = *text;
    size_t start = core_buf_len(text);
    screensheet_work trial = {.asked = work->asked, .line = line, .room = work->room};
    bool is_done = screensheet_run(&trial, text) == SCREENREASON_NONE;
    size_t written = core_buf_len(text) - start;
    core_buf_truncate(text, start);
    *text = before;
    return is_done && (reason != SCREENREASON_SHEET || written < work->asked->present.len);
}

static bool screensheet_works(screensheet_work *work, screensheet_kind kind, uint16_t reason, core_buf_t *text) {
    for (uint8_t index = 0; index < UINT8_MAX; index++) {
        screensheet_trial trial;
        memset(&trial, 0, sizeof trial);
        (void)screensheet_open(work);
        if (!screensheet_aim(work, kind, index, &trial)) return false;
        if (screensheet_helps(work, &trial.line, reason, text)) return true;
    }
    return false;
}

static uint8_t screensheet_only_way(screensheet_work *work, core_buf_t *text) {
    bool goes_back = screensheet_works(work, SCREENSHEET_TAKE_BACK, SCREENREASON_NEWER, text);
    bool begins_again = screensheet_works(work, SCREENSHEET_BEGIN_AGAIN, SCREENREASON_NEWER, text);
    if (goes_back && begins_again) return SCREENSHEET_WAY_USUAL;
    if (goes_back) return SCREENSHEET_WAY_ONLY_UNDO;
    return begins_again ? SCREENSHEET_WAY_ONLY_STANDARD : SCREENSHEET_WAY_NONE;
}

uint8_t screensheet_way_out(screensheet_work *work, uint16_t reason, core_buf_t *text) {
    bool has_way = false;
    if (reason == SCREENREASON_NEWER) return screensheet_only_way(work, text);
    for (size_t index = 0; index < sizeof screensheet_plan / sizeof screensheet_plan[0]; index++) {
        const screensheet_way *way = &screensheet_plan[index];
        if (way->reason != reason) continue;
        if (screensheet_works(work, way->kind, reason, text)) return way->words;
        has_way = true;
    }
    return has_way ? SCREENSHEET_WAY_NONE : SCREENSHEET_WAY_USUAL;
}
