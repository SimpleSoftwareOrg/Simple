#include <stdlib.h>
#include <string.h>

#include "lib/view/findlist/tests/findlist_kit.h"

enum { FIND_PIECES = 16, FIND_TITLE = 4, FIND_LINE = 64, FIND_HEAD = 6, FIND_KEY = 8, FIND_SHARE = 15, FIND_USED = 9 };

typedef struct find_text {
    char shown[FIND_LINE];
    char plain[FIND_LINE];
    core_str_t text;
    core_str_t folded;
} find_text;

typedef struct find_entry {
    find_text title;
    find_text words;
    char name[FIND_KEY];
} find_entry;

typedef struct find_bytes {
    const uint8_t *data;
    size_t size;
    size_t offset;
} find_bytes;

static const char *const find_shown[FIND_PIECES] = {"a", "A", "ä", "b", "s", "ß", "S", "Я", "я", " ", "-", "a\xCC\x88", "й", "\xFF", "æ", " b"};
static const char *const find_plain[FIND_PIECES] = {"a", "a", "a", "b", "s", "ss", "s", "я", "я", " ", " ", "a", "и", "\xEF\xBF\xBD", "ae", " b"};

static find_entry find_entries[FINDLIST_LAST][FINDLIST_ACTIONS_MAX];
static findlist_action find_actions[FINDLIST_ACTIONS_MAX];
static findlist_place find_places[FINDLIST_LAST][FINDLIST_ACTIONS_MAX];
static char find_used_names[FINDLIST_USED_MAX][FIND_KEY * 2];
static core_str_t find_used[FINDLIST_USED_MAX];
static bool find_taken[FINDLIST_LAST][FINDLIST_ACTIONS_MAX];

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static void find_require(bool holds) {
    if (!holds) abort();
}

static uint32_t find_next(find_bytes *bytes, uint32_t most) {
    uint32_t value = bytes->data[bytes->offset % bytes->size] + (uint32_t)(bytes->offset / bytes->size);
    bytes->offset++;
    return value % most;
}

static void find_words(find_text *text, find_bytes *bytes, uint32_t pieces) {
    core_buf_t shown;
    core_buf_t plain;
    find_require(core_buf_init(&shown, text->shown, FIND_LINE) && core_buf_init(&plain, text->plain, FIND_LINE));
    core_buf_put_char(&plain, ' ');
    for (uint32_t index = 0; index < pieces; index++) {
        uint32_t piece = find_next(bytes, FIND_PIECES);
        core_buf_put_str(&shown, core_str_from_cstr(find_shown[piece]));
        for (const char *letter = find_plain[piece]; *letter != '\0'; letter++) {
            if (*letter != ' ' || text->plain[core_buf_len(&plain) - 1] != ' ') core_buf_put_char(&plain, *letter);
        }
    }
    if (text->plain[core_buf_len(&plain) - 1] != ' ') core_buf_put_char(&plain, ' ');
    text->text = core_buf_str(&shown);
    text->folded = core_buf_str(&plain);
}

static void find_name(char *name, uint32_t number) {
    core_buf_t line;
    find_require(core_buf_init(&line, name, FIND_KEY));
    core_buf_put_char(&line, 'n');
    core_buf_put_u64(&line, number);
}

static uint32_t find_class(const find_text *typed, const find_entry *entry) {
    size_t first = core_str_find((core_str_t){typed->folded.ptr + 1, typed->folded.len - 1}, core_str_from_cstr(" ")) + 1;
    for (size_t start = 0; start + 1 < typed->folded.len;) {
        core_str_t rest = {typed->folded.ptr + start, typed->folded.len - start};
        core_str_t word = {rest.ptr, core_str_find((core_str_t){rest.ptr + 1, rest.len - 1}, core_str_from_cstr(" ")) + 1};
        if (core_str_find(entry->title.folded, word) == CORE_NPOS && core_str_find(entry->words.folded, word) == CORE_NPOS) return 0;
        start += word.len;
    }
    if (core_str_eq(entry->title.folded, typed->folded)) return 1;
    return core_str_starts_with(entry->title.folded, (core_str_t){typed->folded.ptr, first}) ? 2 : 3;
}

static uint32_t find_used_at(const findlist_lists *lists, uint32_t source, const char *name) {
    static const char *const words[FINDLIST_LAST] = {"do ", "go ", "panel ", "found "};
    core_str_t word = core_str_from_cstr(words[source]);
    uint32_t index = 0;
    for (; index < lists->used_count; index++) {
        core_str_t used = find_used[index];
        if (core_str_starts_with(used, word) && core_str_eq((core_str_t){used.ptr + word.len, used.len - word.len}, core_str_from_cstr(name))) break;
    }
    return index;
}

static uint32_t find_score(const findlist_lists *lists, const find_text *typed, uint32_t source, uint32_t number) {
    const find_entry *entry = &find_entries[source][number];
    if (find_taken[source][number]) return 0;
    if (source == FINDLIST_FOUND) return 1;
    if (source == FINDLIST_DO && (find_actions[number].right & (FINDLIST_KIT_LEAD | FINDLIST_KIT_WORKER)) == 0) return 0;
    uint32_t class = find_class(typed, entry);
    return class == 0 ? 0 : class * 100u + find_used_at(lists, source, entry->name);
}

static uint32_t find_shown_in(const findlist_lists *lists, const find_text *typed, uint32_t source, uint32_t count) {
    uint32_t shown = 0;
    for (uint32_t number = 0; number < count; number++) shown += find_score(lists, typed, source, number) != 0 ? 1u : 0u;
    return shown;
}

static uint32_t find_best(const findlist_lists *lists, const find_text *typed, uint32_t source, uint32_t count) {
    uint32_t best = count;
    uint32_t least = UINT32_MAX;
    for (uint32_t number = 0; number < count; number++) {
        uint32_t score = find_score(lists, typed, source, number);
        if (score == 0 || score >= least) continue;
        least = score;
        best = number;
    }
    find_require(best < count);
    find_taken[source][best] = true;
    return best;
}

static void find_compare(const findlist_lists *lists, const find_text *typed, const uint32_t *counts) {
    uint32_t shown[FINDLIST_LAST];
    uint32_t free_rows = FINDLIST_ROWS_MAX;
    uint32_t row = 0;
    uint32_t all = 0;
    memset(find_taken, 0, sizeof find_taken);
    for (uint32_t source = 0; source < FINDLIST_LAST; source++) {
        shown[source] = find_shown_in(lists, typed, source, counts[source]);
        all += shown[source];
        free_rows -= shown[source] < FIND_SHARE ? shown[source] : FIND_SHARE;
    }
    for (uint32_t source = 0; source < FINDLIST_LAST; source++) {
        for (uint32_t taken = 0; taken < shown[source] && (taken < FIND_SHARE || free_rows > 0); taken++) {
            const findlist_row *given = &findlist_kit_rows.rows[row];
            find_require(row < findlist_kit_rows.count && given->group == source);
            find_require(given->number == find_best(lists, typed, source, counts[source]));
            free_rows -= taken < FIND_SHARE ? 0u : 1u;
            row++;
        }
    }
    find_require(findlist_kit_rows.count == row && findlist_kit_rows.left_out == all - row);
}

static void find_compare_before(const findlist_lists *lists, const uint32_t *counts) {
    uint32_t last = 0;
    uint32_t closed = 0;
    for (uint32_t number = 0; number < counts[FINDLIST_PANELS]; number++) closed += lists->panels.rows[number].open ? 0u : 1u;
    for (uint32_t index = 0; index < findlist_kit_rows.count; index++) {
        const findlist_row *row = &findlist_kit_rows.rows[index];
        bool first = !find_taken[row->source][row->number];
        find_require(first && (row->group == FINDLIST_LAST ? index == last : row->group == FINDLIST_PANELS));
        find_taken[row->source][row->number] = true;
        last += row->group == FINDLIST_LAST ? 1u : 0u;
        if (row->source == FINDLIST_PANELS && !lists->panels.rows[row->number].open) closed--;
    }
    find_require(last <= FINDLIST_LAST_ROWS && closed == findlist_kit_rows.left_out);
}

static void find_press_action(const findlist_action *action, const findlist_row *row, const findlist_choice *choice) {
    find_require((action->right & (FINDLIST_KIT_LEAD | FINDLIST_KIT_WORKER)) != 0);
    find_require(row->grey == (action->right == FINDLIST_KIT_LEAD));
    if (row->grey) {
        find_require(choice->deed == FINDLIST_NOTHING && findlist_kit_is(row->note, "later"));
    } else if (action->can_be_undone) {
        find_require(choice->deed == FINDLIST_RUN && core_str_eq(choice->name, row->name));
    } else {
        find_require(choice->deed == FINDLIST_OPEN_PAGE && findlist_kit_is(choice->name, "page"));
    }
}

static void find_press(const findlist_lists *lists) {
    static const findlist_deed deeds[FINDLIST_LAST] = {FINDLIST_RUN, FINDLIST_OPEN_SCREEN, FINDLIST_OPEN_PANEL, FINDLIST_OPEN_FOUND};
    for (uint32_t index = 0; index < findlist_kit_rows.count; index++) {
        const findlist_row *row = &findlist_kit_rows.rows[index];
        findlist_choice choice = findlist_kit_choose(lists, findlist_kit_key(index));
        if (row->source == FINDLIST_DO) {
            find_press_action(&lists->actions[row->number], row, &choice);
        } else {
            find_require(choice.deed == deeds[row->source] && !row->grey && core_str_eq(choice.name, row->name));
        }
    }
}

static void find_fill(find_bytes *bytes, const uint32_t *counts) {
    for (uint32_t source = 0; source < FINDLIST_LAST; source++) {
        for (uint32_t number = 0; number < counts[source]; number++) {
            find_entry *entry = &find_entries[source][number];
            find_words(&entry->title, bytes, find_next(bytes, FIND_TITLE + 1));
            find_words(&entry->words, bytes, find_next(bytes, FIND_TITLE));
            find_name(entry->name, number);
            find_places[source][number] = (findlist_place){.name = core_str_from_cstr(entry->name), .title = entry->title.text};
            find_places[source][number].words = entry->words.text;
            find_places[source][number].open = find_next(bytes, 2) == 1;
            if (source != FINDLIST_DO) continue;
            find_actions[number] = (findlist_action){.name = core_str_from_cstr(entry->name), .title = entry->title.text, .words = entry->words.text};
            find_actions[number].page = core_str_from_cstr("page");
            find_actions[number].right = 1u << find_next(bytes, 3);
            find_actions[number].can_be_undone = find_next(bytes, 2) == 1;
        }
    }
}

static void find_fill_used(find_bytes *bytes, size_t count) {
    static const char *const words[] = {"do n", "go n", "panel n", "found n", "n"};
    for (size_t index = 0; index < count; index++) {
        core_buf_t line;
        find_require(core_buf_init(&line, find_used_names[index], sizeof find_used_names[index]));
        core_buf_put_str(&line, core_str_from_cstr(words[find_next(bytes, 5)]));
        core_buf_put_u64(&line, find_next(bytes, 8));
        find_used[index] = core_buf_str(&line);
    }
}

static void find_try_raw(const findlist_lists *lists, const find_bytes *bytes) {
    core_str_t raw = {(const char *)bytes->data, bytes->size};
    findlist_choice choice = findlist_choose(lists, raw);
    find_require(choice.deed != FINDLIST_RUN || (lists->actions != NULL && raw.len > 3));
    find_require(findlist_find(lists, raw, &findlist_kit_room, &findlist_kit_rows));
    find_press(lists);
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    static const findlist_kit_person person = {.rights = FINDLIST_KIT_LEAD | FINDLIST_KIT_WORKER, .later = FINDLIST_KIT_LEAD, .reason = "later"};
    static find_text typed;
    find_bytes bytes = {.data = data, .size = size};
    if (size < FIND_HEAD) return 0;
    const uint32_t counts[FINDLIST_LAST] = {find_next(&bytes, FINDLIST_ACTIONS_MAX + 1), find_next(&bytes, FINDLIST_SCREENS_MAX + 1),
                                            find_next(&bytes, FINDLIST_PANELS_MAX + 1), find_next(&bytes, FINDLIST_FOUND_MAX + 1)};
    findlist_lists lists = findlist_kit_actions(find_actions, counts[FINDLIST_DO]);
    lists.screens = (findlist_places){.rows = find_places[FINDLIST_GO_TO], .count = counts[FINDLIST_GO_TO]};
    lists.panels = (findlist_places){.rows = find_places[FINDLIST_PANELS], .count = counts[FINDLIST_PANELS]};
    lists.found = (findlist_places){.rows = find_places[FINDLIST_FOUND], .count = counts[FINDLIST_FOUND]};
    lists.used = find_used;
    lists.used_count = find_next(&bytes, FIND_USED);
    lists.person = &person;
    find_words(&typed, &bytes, find_next(&bytes, FIND_PIECES));
    find_fill(&bytes, counts);
    find_fill_used(&bytes, lists.used_count);
    find_require(findlist_find(&lists, typed.text, &findlist_kit_room, &findlist_kit_rows));
    memset(find_taken, 0, sizeof find_taken);
    if (typed.folded.len > 1) {
        find_compare(&lists, &typed, counts);
    } else {
        find_compare_before(&lists, counts);
    }
    find_press(&lists);
    find_try_raw(&lists, &bytes);
    return 0;
}
