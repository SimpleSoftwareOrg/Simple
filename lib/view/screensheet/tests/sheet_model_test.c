#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/sim/simrng/simrng.h"
#include "lib/view/screensheet/tests/sheet_kit.h"
#include "lib/view/screensheet/tests/sheet_model.h"

enum { WALK_COUNT = 48, WALK_STEPS = 400, WALK_REASONS = 64, WALK_LINE = 128 };
enum { WALK_MIXED = 0, WALK_HOARDS, WALK_ADDS };

typedef struct walk_world {
    sheet_model_world world;
    sheet_model_sheet back;
    char club_text[SHEET_MODEL_TEXT];
    char own_text[SHEET_MODEL_TEXT];
    char back_text[SHEET_MODEL_TEXT];
    char compiled[SHEET_MODEL_TEXT];
    char without[SHEET_MODEL_ITEMS + 1];
    bool has_back;
    uint8_t style;
    uint8_t items;
} walk_world;

static walk_world g_walk;
static sheet_model_world g_walk_next;
static sheet_model_list g_walk_base;
static sheet_model_list g_walk_page;
static size_t g_walk_reasons[WALK_REASONS];
static char g_walk_want[SHEET_MODEL_TEXT];
static char g_walk_line[WALK_LINE];

static uint8_t walk_below(simrng_t *random, uint8_t bound) {
    return simrng_below(random, bound) & UINT8_MAX;
}

static uint8_t walk_pick(simrng_t *random) {
    if (g_walk_page.count > 0 && walk_below(random, 100) < 55) return g_walk_page.names[walk_below(random, g_walk_page.count)];
    return walk_below(random, g_walk.items);
}

static void walk_write_program(void) {
    const sheet_model_world *world = &g_walk.world;
    size_t gone = 0;
    g_walk.compiled[0] = '\0';
    for (uint8_t index = 0; index < world->compiled.count; index++) {
        if (index > 0) (void)strcat(g_walk.compiled, " ");
        (void)strcat(g_walk.compiled, sheet_model_name(world->compiled.names[index]));
    }
    for (uint8_t name = 0; name < SHEET_MODEL_ITEMS; name++) {
        if (world->gone[name]) g_walk.without[gone++] = sheet_model_name(name)[0];
    }
    g_walk.without[gone] = '\0';
}

static void walk_change_program(simrng_t *random) {
    sheet_model_world *world = &g_walk.world;
    uint8_t name = walk_below(random, g_walk.items);
    uint8_t other = walk_below(random, g_walk.items);
    uint32_t room = g_walk.items == SHEET_MODEL_ITEMS ? SHEET_MODEL_SHOWN : world->most + 2U;
    if (sheet_model_name(name)[1] == '\0' && walk_below(random, 3) == 0) world->gone[name] = !world->gone[name] && walk_below(random, 2) == 0;
    if (world->kind == SHEET_MODEL_STANDARD) {
        if (world->compiled.count > 1) sheet_model_take(&world->compiled, other);
        bool has_room = world->compiled.count < room && !sheet_model_has(&world->compiled, name);
        if (has_room) sheet_model_put(&world->compiled, walk_below(random, (world->compiled.count + 1) & UINT8_MAX), name);
    }
    walk_write_program();
}

static sheet_model_word walk_word(simrng_t *random) {
    static const sheet_model_word words[3][8] = {
        {SHEET_MODEL_MOVE, SHEET_MODEL_ADD, SHEET_MODEL_ADD, SHEET_MODEL_CLOSE, SHEET_MODEL_CLOSE, SHEET_MODEL_SET, SHEET_MODEL_SIZE, SHEET_MODEL_TITLE},
        {SHEET_MODEL_CLOSE, SHEET_MODEL_CLOSE, SHEET_MODEL_SET, SHEET_MODEL_SET, SHEET_MODEL_SIZE, SHEET_MODEL_SIZE, SHEET_MODEL_SIZE, SHEET_MODEL_ADD},
        {SHEET_MODEL_ADD, SHEET_MODEL_ADD, SHEET_MODEL_ADD, SHEET_MODEL_ADD, SHEET_MODEL_ADD, SHEET_MODEL_SET, SHEET_MODEL_MOVE, SHEET_MODEL_CLOSE},
    };
    if (g_walk.style == WALK_MIXED && walk_below(random, 40) == 0) return SHEET_MODEL_FOLLOW;
    if (g_walk.style == WALK_MIXED && walk_below(random, 200) == 0) return SHEET_MODEL_AGAIN;
    return words[g_walk.style][walk_below(random, 8)];
}

static uint8_t walk_value(simrng_t *random, const sheet_model_line *line) {
    bool hoards = g_walk.style == WALK_HOARDS;
    if (line->word == SHEET_MODEL_TITLE) return (1 + walk_below(random, 2)) & UINT8_MAX;
    if (line->word == SHEET_MODEL_SIZE) return hoards ? (1 + walk_below(random, 3)) & UINT8_MAX : walk_below(random, 4);
    if (line->word != SHEET_MODEL_SET || walk_below(random, 4) == 0) return 0;
    return line->key == 0 ? (3 + walk_below(random, 38)) & UINT8_MAX : (1 + walk_below(random, 2)) & UINT8_MAX;
}

static void walk_make_line(simrng_t *random, sheet_model_line *line) {
    *line = (sheet_model_line){.word = walk_word(random), .name = walk_pick(random), .target = walk_pick(random), .key = walk_below(random, 2)};
    if (walk_below(random, 4) == 0) line->target = SHEET_MODEL_PAGE;
    bool has_place = line->word == SHEET_MODEL_MOVE || (line->word == SHEET_MODEL_ADD && walk_below(random, 2) == 0);
    if (has_place) line->side = (1 + walk_below(random, 2)) & UINT8_MAX;
    line->value = walk_value(random, line);
}

static void walk_say(const char *word) {
    if (g_walk_line[0] != '\0') (void)strcat(g_walk_line, " ");
    (void)strcat(g_walk_line, word);
}

static void walk_say_line(const sheet_model_line *line) {
    static const char *const words[] = {"move", "add", "close", "set", "size", "title", "set . order standard", "standard"};
    g_walk_line[0] = '\0';
    walk_say(words[line->word]);
    if (line->word == SHEET_MODEL_TITLE) walk_say(sheet_model_title(line->value));
    if (line->word >= SHEET_MODEL_TITLE) return;
    walk_say(sheet_model_name(line->name));
    if (line->word == SHEET_MODEL_SET) walk_say(line->key == 0 ? "rows" : "show");
    if (line->word == SHEET_MODEL_SET) walk_say(sheet_model_value(line->key, line->value));
    if (line->word == SHEET_MODEL_SIZE) walk_say(sheet_model_width(line->value));
    if (line->side == SHEET_MODEL_NOWHERE) return;
    walk_say(line->side == SHEET_MODEL_TOP ? "top" : "bottom");
    walk_say(line->target == SHEET_MODEL_PAGE ? "." : sheet_model_name(line->target));
}

static uint16_t walk_apply(bool is_owner, const char *before, const char *instruction) {
    const sheet_model_world *world = &g_walk.world;
    sheet_kit_try how = {.without = g_walk.without, .before = before, .instruction = instruction, .sheet_max = world->sheet_max, .most = world->most};
    how.compiled = world->kind == SHEET_MODEL_STANDARD ? g_walk.compiled : NULL;
    how.club = g_walk.club_text;
    how.present = is_owner ? g_walk.club_text : g_walk.own_text;
    how.is_own_page = is_owner || world->kind == SHEET_MODEL_OWN;
    return sheet_kit_apply(&how);
}

static bool walk_page_is_right(ctest_t *test) {
    const char *compiled = g_walk.world.kind == SHEET_MODEL_STANDARD ? g_walk.compiled : NULL;
    const char *club = g_walk.world.kind == SHEET_MODEL_OWN ? NULL : g_walk.club_text;
    g_walk_want[0] = '\0';
    sheet_model_lay(&g_walk.world, &g_walk_base, &g_walk_page);
    for (uint8_t index = 0; index < g_walk_page.count; index++) {
        if (index > 0) (void)strcat(g_walk_want, " ");
        (void)strcat(g_walk_want, sheet_model_name(g_walk_page.names[index]));
        if (g_walk_page.fresh[index]) (void)strcat(g_walk_want, "*");
    }
    const char *shown = sheet_kit_shown(&(sheet_kit_page){compiled, club, g_walk.own_text, g_walk.without});
    if (strcmp(shown, g_walk_want) == 0) return true;
    CHECK_EQ_STR(test, shown, g_walk_want);
    CHECK_EQ_STR(test, g_walk.own_text, g_walk_line);
    return false;
}

static void walk_go_on(bool is_owner) {
    g_walk_next.is_owner = false;
    if (!is_owner) {
        g_walk.back = g_walk.world.own;
        g_walk.has_back = true;
        (void)strcpy(g_walk.back_text, g_walk.own_text);
    }
    g_walk.world = g_walk_next;
    (void)strcpy(is_owner ? g_walk.club_text : g_walk.own_text, g_walk_want);
}

static bool walk_change(ctest_t *test, simrng_t *random, bool is_owner) {
    sheet_model_line line;
    const char *present = is_owner ? g_walk.club_text : g_walk.own_text;
    g_walk_next = g_walk.world;
    g_walk_next.is_owner = is_owner;
    sheet_model_lay(&g_walk_next, &g_walk_base, &g_walk_page);
    walk_make_line(random, &line);
    walk_say_line(&line);
    uint16_t wanted = sheet_model_apply(&g_walk_next, &line, present, g_walk_want);
    uint16_t reason = walk_apply(is_owner, NULL, g_walk_line);
    g_walk_reasons[wanted]++;
    if (wanted != 0) g_walk_want[0] = '\0';
    if (reason != wanted || strcmp(sheet_kit_out(), g_walk_want) != 0) {
        CHECK_EQ_STR(test, g_walk_line, present);
        CHECK_EQ_STR(test, g_walk.compiled, g_walk.without);
        CHECK_EQ_U64(test, reason, wanted);
        CHECK_EQ_STR(test, sheet_kit_out(), g_walk_want);
        return false;
    }
    if (reason == 0) walk_go_on(is_owner);
    return walk_page_is_right(test);
}

static bool walk_undo(ctest_t *test) {
    if (!g_walk.has_back) return walk_apply(false, NULL, "undo") == SCREENREASON_NO_UNDO;
    if (walk_apply(false, g_walk.back_text, "undo") != 0 || strcmp(sheet_kit_out(), g_walk.back_text) != 0) return false;
    g_walk.world.own = g_walk.back;
    g_walk.has_back = false;
    (void)strcpy(g_walk.own_text, g_walk.back_text);
    return walk_page_is_right(test);
}

static void walk_begin(simrng_t *random, uint8_t seed) {
    static const size_t bytes[] = {60, 90, 120, 180, 1024, 4096};
    static const uint16_t mosts[] = {3, 5, 8, 12};
    bool is_large = seed % 4 == 0;
    memset(&g_walk, 0, sizeof g_walk);
    g_walk.style = seed % 8 == 0 ? WALK_HOARDS : is_large ? WALK_ADDS : WALK_MIXED;
    g_walk.items = is_large ? SHEET_MODEL_ITEMS : 16;
    g_walk.world.kind = seed % 3;
    g_walk.world.most = is_large ? 40 : mosts[walk_below(random, 4)];
    g_walk.world.sheet_max = is_large ? 4096 : bytes[walk_below(random, 6)];
    g_walk.world.own.has_later = seed % 5 == 0;
    sheet_model_write(&g_walk.world.own, g_walk.own_text);
    for (uint32_t index = 0; index < g_walk.world.most; index++) walk_change_program(random);
}

static bool walk_one(ctest_t *test, simrng_t *random) {
    uint8_t what = walk_below(random, 100);
    if (what < (g_walk.style == WALK_HOARDS ? 28 : g_walk.style == WALK_ADDS ? 2 : 12)) {
        walk_change_program(random);
        return walk_page_is_right(test);
    }
    if (what < 40 && what >= 34) return walk_undo(test);
    return walk_change(test, random, what < 34 && g_walk.world.kind != SHEET_MODEL_OWN);
}

static void t_a_second_model_gives_the_same_page_text_and_reason(ctest_t *test) {
    static const uint8_t reached[] = {0, 8, 9, 10, 11, 14, 15, 17, 25, 26, 44, 45, 46, 47};
    static simrng_t random;
    size_t failed = 0;
    CHECK_EQ_STR(test, sheet_kit_shown(&(sheet_kit_page){.compiled = "a"}), "a");
    sheet_model_begin();
    for (uint8_t seed = 1; seed <= WALK_COUNT && failed == 0; seed++) {
        simrng_seed(&random, seed);
        walk_begin(&random, seed);
        for (size_t step = 0; step < (seed % 8 == 0 ? 3 * WALK_STEPS : WALK_STEPS) && failed == 0; step++) {
            if (!walk_one(test, &random)) failed = seed;
        }
    }
    CHECK_EQ_U64(test, failed, 0);
    for (size_t index = 0; index < sizeof reached / sizeof reached[0] && failed == 0; index++) {
        if (g_walk_reasons[reached[index]] == 0) CHECK_EQ_U64(test, reached[index], 0);
    }
}

CTEST_SUITE("screensheet_model",
    { "a_second_model_gives_the_same_page_text_and_reason", t_a_second_model_gives_the_same_page_text_and_reason })
