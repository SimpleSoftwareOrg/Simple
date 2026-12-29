#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lib/ds/folderhold/folderhold.h"

enum { OWNERS = 5, PATHS = 39, NAMES = 3, PARTS = 3, TEXT = 12, HEAD = 2, WISHED = 4, STEPS = 64, FEW_STEPS = 16, KINDS = 2 };

enum { ROOM = 3, STARTED = FOLDERHOLD_ROWS - ROOM, SHAPES = 4, STRIDE = 16, WINDOW = 256, UP = 240, FIRST_OWNER = 1000, DIGITS = 5 };

typedef enum { TAKE = 3, ASK, FREE, FREE_KIND, MEETS, ACTIONS } action;

typedef struct step {
    uint32_t action;
    uint32_t owner;
    folderhold_kind kind;
    uint32_t count;
    uint32_t places[WISHED];
    core_str_t paths[WISHED];
} step;

typedef struct verdict {
    folderhold_rc rc;
    uint32_t index;
    uint32_t owner;
    uint32_t place;
} verdict;

typedef struct list {
    uint32_t kinds[OWNERS][PATHS];
    uint32_t born[OWNERS][PATHS];
    uint32_t block[OWNERS];
    uint32_t clock;
    uint32_t count;
} list;

static folderhold g_small;
static folderhold g_large;
static folderhold g_start;
static folderhold g_zero;
static list g_list;
static step g_step;
static char g_texts[PATHS][TEXT];
static uint32_t g_lengths[PATHS];
static bool g_meet[PATHS][PATHS];

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static void require(bool holds) {
    if (!holds) abort();
}

static void write_text(uint32_t place, uint32_t parts, uint32_t number) {
    static const char *const names[NAMES] = {"a/", "ab/", "b/"};
    for (uint32_t part = 0; part < parts; part++) {
        const char *name = names[number % NAMES];
        memcpy(g_texts[place] + g_lengths[place], name, strlen(name));
        g_lengths[place] += strlen(name) & UINT32_MAX;
        number /= NAMES;
    }
}

static void write_paths(void) {
    uint32_t place = 0;
    for (uint32_t parts = 1, most = NAMES; parts <= PARTS; parts++, most *= NAMES) {
        for (uint32_t number = 0; number < most; number++) write_text(place++, parts, number);
    }
    require(place == PATHS);
    for (uint32_t left = 0; left < PATHS; left++) {
        for (uint32_t right = 0; right < PATHS; right++) {
            uint32_t shorter = g_lengths[left] < g_lengths[right] ? g_lengths[left] : g_lengths[right];
            g_meet[left][right] = memcmp(g_texts[left], g_texts[right], shorter) == 0;
        }
    }
}

static void write_start(void) {
    static char texts[STRIDE][DIGITS + 2];
    static core_str_t paths[STRIDE];
    for (uint32_t row = 0; row < STARTED; row += STRIDE) {
        uint32_t count = STARTED - row < STRIDE ? STARTED - row : STRIDE;
        for (uint32_t index = 0; index < count; index++) {
            uint32_t number = row + index;
            memcpy(texts[index], "x/", 2);
            for (uint32_t digit = 0; digit < DIGITS; digit++, number /= 10) texts[index][2 + digit] = "0123456789"[number % 10];
            paths[index] = (core_str_t){texts[index], sizeof texts[index]};
        }
        folderhold_wish wish = {.owner = FIRST_OWNER + row, .paths = paths, .count = count, .kind = FOLDERHOLD_EXPECTED};
        require(folderhold_take(&g_large, &wish).rc == FOLDERHOLD_TAKEN);
    }
    memcpy(&g_start, &g_large, sizeof g_start);
}

static uint32_t place_of(uint32_t byte) {
    static const uint32_t firsts[PARTS] = {0, 3, 12};
    static const uint32_t counts[PARTS] = {3, 9, 27};
    if (byte >= UP) return PATHS;
    return firsts[byte % PARTS] + byte / PARTS % counts[byte % PARTS];
}

static uint32_t count_of(uint8_t byte) {
    return byte / ACTIONS % WISHED + 1u;
}

static step step_of(const uint8_t *record) {
    step now = {.action = record[0] % ACTIONS, .owner = record[1] % OWNERS, .count = count_of(record[0])};
    now.kind = record[1] / OWNERS % KINDS == 0 ? FOLDERHOLD_RESERVED : FOLDERHOLD_EXPECTED;
    for (uint32_t index = 0; index < now.count; index++) {
        uint32_t place = place_of(record[HEAD + index]);
        now.places[index] = place;
        now.paths[index] = place == PATHS ? core_str_from_cstr("a/..") : (core_str_t){g_texts[place], g_lengths[place] - 1u};
    }
    return now;
}

static bool is_before(uint32_t owner, uint32_t place, const verdict *other) {
    if (g_list.block[owner] != g_list.block[other->owner]) return g_list.block[owner] < g_list.block[other->owner];
    return g_list.born[owner][place] < g_list.born[owner][other->place];
}

static verdict holder_of(const step *now, uint32_t index) {
    verdict first = {.rc = FOLDERHOLD_TAKEN};
    for (uint32_t cell = 0; cell < OWNERS * PATHS; cell++) {
        uint32_t owner = cell / PATHS;
        uint32_t place = cell % PATHS;
        if (owner == now->owner || (g_list.kinds[owner][place] & FOLDERHOLD_RESERVED) == 0) continue;
        if (!g_meet[place][now->places[index]]) continue;
        if (first.rc == FOLDERHOLD_TAKEN || is_before(owner, place, &first)) first = (verdict){FOLDERHOLD_HELD, index, owner, place};
    }
    return first;
}

static uint32_t rows_wanted(const step *now) {
    bool counted[PATHS] = {false};
    uint32_t count = 0;
    for (uint32_t index = 0; index < now->count; index++) {
        uint32_t place = now->places[index];
        if (g_list.kinds[now->owner][place] == 0 && !counted[place]) count++;
        counted[place] = true;
    }
    return count;
}

static verdict judge(const step *now, uint32_t room) {
    for (uint32_t index = 0; index < now->count; index++) {
        if (now->places[index] == PATHS) return (verdict){.rc = FOLDERHOLD_BAD_PATH, .index = index};
    }
    for (uint32_t index = 0; index < now->count && now->kind == FOLDERHOLD_RESERVED; index++) {
        verdict held = holder_of(now, index);
        if (held.rc == FOLDERHOLD_HELD) return held;
    }
    return (verdict){.rc = g_list.count + rows_wanted(now) > room ? FOLDERHOLD_FULL : FOLDERHOLD_TAKEN};
}

static bool has_rows(uint32_t owner) {
    for (uint32_t place = 0; place < PATHS; place++) {
        if (g_list.kinds[owner][place] != 0) return true;
    }
    return false;
}

static void enter(const step *now) {
    if (!has_rows(now->owner)) g_list.block[now->owner] = ++g_list.clock;
    for (uint32_t index = 0; index < now->count; index++) {
        uint32_t *kinds = &g_list.kinds[now->owner][now->places[index]];
        if (*kinds == 0) {
            g_list.born[now->owner][now->places[index]] = ++g_list.clock;
            g_list.count++;
        }
        *kinds |= now->kind;
    }
}

static uint32_t strike(uint32_t owner, uint32_t gone) {
    uint32_t freed = 0;
    for (uint32_t place = 0; place < PATHS; place++) {
        uint32_t *kinds = &g_list.kinds[owner][place];
        if ((*kinds & gone) == 0) continue;
        freed++;
        *kinds &= ~gone;
        if (*kinds == 0) g_list.count--;
    }
    return freed;
}

static uint32_t others(const step *now) {
    bool meets[OWNERS] = {false};
    uint32_t count = 0;
    if (now->places[0] == PATHS) return 0;
    for (uint32_t cell = 0; cell < OWNERS * PATHS; cell++) {
        bool expected = (g_list.kinds[cell / PATHS][cell % PATHS] & FOLDERHOLD_EXPECTED) != 0;
        if (expected && g_meet[cell % PATHS][now->places[0]]) meets[cell / PATHS] = true;
    }
    for (uint32_t owner = 0; owner < OWNERS; owner++) count += meets[owner] && owner != now->owner ? 1u : 0u;
    return count;
}

static void check_answer(const folderhold_answer *answer, const verdict *wanted) {
    require(answer->rc == wanted->rc && answer->index == wanted->index);
    if (wanted->rc != FOLDERHOLD_HELD) {
        require(answer->owner == 0 && answer->path.len == 0);
        return;
    }
    require(answer->owner == wanted->owner + 1u);
    require(core_str_eq(answer->path, (core_str_t){g_texts[wanted->place], g_lengths[wanted->place] - 1u}));
}

static uint32_t held(const folderhold *book, uint64_t owner, uint32_t kinds) {
    uint32_t count = 0;
    for (uint32_t place = 0; place < book->count; place++) {
        if (book->rows[place].owner == owner && (book->rows[place].kinds & kinds) != 0) count++;
    }
    return count;
}

static uint32_t count_free(folderhold *book, uint64_t owner) {
    const uint32_t before = held(book, owner, FOLDERHOLD_RESERVED | FOLDERHOLD_EXPECTED);
    folderhold_free(book, owner);
    return before - held(book, owner, FOLDERHOLD_RESERVED | FOLDERHOLD_EXPECTED);
}

static uint32_t count_free_kind(folderhold *book, uint64_t owner, folderhold_kind kind) {
    const uint32_t before = held(book, owner, kind);
    folderhold_free_kind(book, owner, kind);
    return before - held(book, owner, kind);
}

static void play(folderhold *book, const step *now, uint32_t room) {
    folderhold_wish wish = {.owner = now->owner + 1u, .paths = now->paths, .count = now->count, .kind = now->kind};
    if (now->action <= ASK) {
        verdict wanted = judge(now, room);
        folderhold_answer answer = now->action == ASK ? folderhold_ask(book, &wish) : folderhold_take(book, &wish);
        check_answer(&answer, &wanted);
        if (now->action != ASK && wanted.rc == FOLDERHOLD_TAKEN) enter(now);
    } else if (now->action == FREE) {
        require(count_free(book, wish.owner) == strike(now->owner, FOLDERHOLD_RESERVED | FOLDERHOLD_EXPECTED));
    } else if (now->action == FREE_KIND) {
        require(count_free_kind(book, wish.owner, now->kind) == strike(now->owner, now->kind));
    } else {
        require(folderhold_meets(book, wish.owner, wish.paths[0]) == others(now));
    }
}

static uint32_t place_of_row(const folderhold_row *row) {
    uint32_t place = 0;
    while (place < PATHS && (row->length != g_lengths[place] - 1u || memcmp(row->path, g_texts[place], row->length) != 0)) place++;
    require(place < PATHS);
    return place;
}

static void check_rows(const folderhold *book, uint32_t start) {
    verdict last = {0};
    uint32_t end = start + WINDOW < FOLDERHOLD_ROWS ? start + WINDOW : FOLDERHOLD_ROWS;
    require(book->count == start + g_list.count && book->unused == 0);
    for (uint32_t index = start; index < book->count; index++) {
        const folderhold_row *row = &book->rows[index];
        folderhold_row wanted = {.owner = row->owner, .length = row->length};
        verdict here = {.place = place_of_row(row)};
        require(row->owner >= 1 && row->owner <= OWNERS && row->kinds != 0);
        here.owner = (row->owner - 1u) & UINT32_MAX;
        require(row->kinds == g_list.kinds[here.owner][here.place]);
        require(index == start || is_before(last.owner, last.place, &here));
        wanted.kinds = row->kinds;
        memcpy(wanted.path, g_texts[here.place], row->length);
        require(memcmp(row, &wanted, sizeof wanted) == 0);
        last = here;
    }
    require(memcmp(&book->rows[book->count], g_zero.rows, (end - book->count) * sizeof g_zero.rows[0]) == 0);
}

static void check_reserved(void) {
    for (uint32_t cell = 0; cell < OWNERS * PATHS; cell++) {
        if ((g_list.kinds[cell / PATHS][cell % PATHS] & FOLDERHOLD_RESERVED) == 0) continue;
        for (uint32_t other = (cell / PATHS + 1) * PATHS; other < OWNERS * PATHS; other++) {
            bool reserved = (g_list.kinds[other / PATHS][other % PATHS] & FOLDERHOLD_RESERVED) != 0;
            require(!reserved || !g_meet[cell % PATHS][other % PATHS]);
        }
    }
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    bool large = size > 0 && data[0] % SHAPES == SHAPES - 1;
    folderhold *book = large ? &g_large : &g_small;
    uint32_t start = large ? STARTED : 0;
    uint32_t most = large ? FEW_STEPS : STEPS;
    if (g_start.count == 0) {
        write_paths();
        write_start();
    }
    memset(&book->rows[start], 0, (large ? ROOM : WINDOW) * sizeof book->rows[0]);
    memset(&g_list, 0, sizeof g_list);
    book->count = start;
    for (size_t at = 1, steps = 0; at + HEAD < size && at + HEAD + count_of(data[at]) <= size && steps < most; steps++) {
        g_step = step_of(data + at);
        play(book, &g_step, FOLDERHOLD_ROWS - start);
        check_rows(book, start);
        at += HEAD + g_step.count;
    }
    check_reserved();
    require(memcmp(book->rows, g_start.rows, start * sizeof book->rows[0]) == 0);
    require(memcmp(&book->rows[book->count], g_zero.rows, (FOLDERHOLD_ROWS - book->count) * sizeof book->rows[0]) == 0);
    return 0;
}
