#include <stddef.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/sim/simrng/simrng.h"
#include "lib/view/screensheet/tests/sheet_kit.h"

enum { CANON_BLOCKS = 4, CANON_TEXT = 256, CANON_TEXTS = 1200, CANON_STEPS = 12000, CANON_BACK = 4, CANON_ORDERS = 65 };

typedef struct canon_text {
    char text[CANON_TEXT];
    uint64_t page;
} canon_text;

typedef struct canon_walk {
    char back[CANON_BACK][CANON_TEXT];
    size_t depth;
    const char *compiled;
    const char *without;
    bool is_own_page;
} canon_walk;

static const char *const canon_blocks[CANON_BLOCKS] = {"a", "b", "c", "d"};
static const char *const canon_ends[] = {" rows 5", " rows 6", " rows standard", " half", " standard"};
static char g_canon_orders[CANON_ORDERS][CANON_BLOCKS * 2];
static canon_text g_canon_texts[CANON_TEXTS];
static size_t g_canon_count;
static const char *g_canon_twin;

static size_t canon_write_order(char *into, size_t number, size_t length) {
    bool used[CANON_BLOCKS] = {false};
    size_t place = 0;
    for (size_t index = 0; index < length; index++) {
        size_t block = number % CANON_BLOCKS;
        number /= CANON_BLOCKS;
        if (used[block]) return 0;
        used[block] = true;
        if (index > 0) into[place++] = ' ';
        into[place++] = canon_blocks[block][0];
    }
    into[place] = '\0';
    return place;
}

static size_t canon_make_orders(void) {
    size_t count = 1;
    size_t most = 1;
    g_canon_orders[0][0] = '\0';
    for (size_t length = 1; length <= CANON_BLOCKS; length++) {
        most *= CANON_BLOCKS;
        for (size_t number = 0; number < most && count < CANON_ORDERS; number++) {
            if (canon_write_order(g_canon_orders[count], number, length) > 0) count++;
        }
    }
    return count;
}

static uint64_t canon_mix(uint64_t sum, const char *text) {
    for (size_t index = 0; text[index] != '\0'; index++) sum = (sum ^ (unsigned char)text[index]) * 1099511628211U;
    return (sum ^ 255U) * 1099511628211U;
}

static const char *canon_entries(const char *text) {
    const char *entries = strstr(text, "set ");
    const char *widths = strstr(text, "size ");
    if (entries != NULL) return entries;
    return widths == NULL ? "" : widths;
}

static const char *canon_with_later_block(const char *order) {
    static char grown[CANON_BLOCKS * 2 + 2];
    (void)strcpy(grown, order);
    (void)strcat(grown, order[0] == '\0' ? "e" : " e");
    return grown;
}

static uint64_t canon_page(const char *text, bool is_own_page) {
    uint64_t sum = canon_mix(14695981039346656037U, canon_entries(text));
    if (is_own_page) return canon_mix(sum, sheet_kit_shown(&(sheet_kit_page){.own = text}));
    for (size_t index = 0; index < CANON_ORDERS; index++) {
        const char *grown = canon_with_later_block(g_canon_orders[index]);
        sum = canon_mix(sum, sheet_kit_shown(&(sheet_kit_page){.compiled = g_canon_orders[index], .club = "", .own = text}));
        sum = canon_mix(sum, sheet_kit_shown(&(sheet_kit_page){.compiled = grown, .club = "", .own = text}));
    }
    return sum;
}

static bool canon_remember(const char *text, bool is_own_page) {
    for (size_t index = 0; index < g_canon_count; index++) {
        if (strcmp(g_canon_texts[index].text, text) == 0) return true;
    }
    if (g_canon_count >= CANON_TEXTS) return true;
    canon_text *fresh = &g_canon_texts[g_canon_count];
    (void)strcpy(fresh->text, text);
    fresh->page = canon_page(text, is_own_page);
    for (size_t index = 0; index < g_canon_count; index++) {
        if (g_canon_texts[index].page != fresh->page) continue;
        g_canon_twin = g_canon_texts[index].text;
        return false;
    }
    g_canon_count++;
    return true;
}

static void canon_instruction(simrng_t *random, char *into) {
    static const char *const heads[] = {"move ", "add ", "close ", "set ", "size "};
    static const char *const sides[] = {" top ", " bottom "};
    size_t head = simrng_below(random, 5);
    (void)strcpy(into, heads[head]);
    (void)strcat(into, canon_blocks[simrng_below(random, CANON_BLOCKS)]);
    if (head == 3) (void)strcat(into, canon_ends[simrng_below(random, 3)]);
    if (head == 4) (void)strcat(into, canon_ends[3 + simrng_below(random, 2)]);
    if (head == 0 || (head == 1 && simrng_below(random, 2) == 0)) {
        size_t target = simrng_below(random, CANON_BLOCKS + 1);
        (void)strcat(into, sides[simrng_below(random, 2)]);
        (void)strcat(into, target == CANON_BLOCKS ? "." : canon_blocks[target]);
    }
    if (simrng_below(random, 12) == 0) (void)strcpy(into, "set . order standard");
    if (simrng_below(random, 25) == 0) (void)strcpy(into, "standard");
}

static bool canon_undo(canon_walk *walk) {
    const char *now = walk->back[walk->depth];
    sheet_kit_try how = {.compiled = walk->compiled, .present = now, .instruction = "undo", .is_own_page = walk->is_own_page};
    if (walk->depth == 0) return sheet_kit_apply(&how) == SCREENREASON_NO_UNDO && sheet_kit_text()[0] == '\0';
    how.before = walk->back[walk->depth - 1];
    if (sheet_kit_apply(&how) != 0 || strcmp(sheet_kit_text(), how.before) != 0) return false;
    walk->depth--;
    return true;
}

static void canon_push(canon_walk *walk, const char *text) {
    if (walk->depth + 1 == CANON_BACK) {
        memmove(walk->back[0], walk->back[1], sizeof walk->back - sizeof walk->back[0]);
        walk->depth--;
    }
    walk->depth++;
    (void)strcpy(walk->back[walk->depth], text);
}

static bool canon_is_laid(const canon_walk *walk, const char *text, const char *instruction) {
    static char laid[CANON_TEXT];
    sheet_kit_page page = {walk->compiled, walk->is_own_page ? NULL : "", text, walk->without};
    (void)strcpy(laid, sheet_kit_shown(&page));
    if (strstr(text, "order ") != NULL && strchr(laid, '*') != NULL) return false;
    if (laid[0] != '\0' || strcmp(instruction, "standard") == 0) return true;
    page.own = walk->back[walk->depth];
    return sheet_kit_shown(&page)[0] == '\0';
}

static bool canon_change(canon_walk *walk, const char *instruction) {
    static char after[CANON_TEXT];
    const char *now = walk->back[walk->depth];
    sheet_kit_try how = {.compiled = walk->compiled, .present = now, .instruction = instruction, .is_own_page = walk->is_own_page};
    how.without = walk->without;
    uint16_t reason = sheet_kit_apply(&how);
    if (reason != 0) return sheet_kit_text()[0] == '\0' && sheet_kit_sentence()[0] != '\0';
    if (strcmp(sheet_kit_text(), now) == 0 || strlen(sheet_kit_text()) >= CANON_TEXT) return false;
    (void)strcpy(after, sheet_kit_text());
    if (!canon_is_laid(walk, after, instruction)) return false;
    canon_push(walk, after);
    return true;
}

static bool canon_step(simrng_t *random, canon_walk *walk) {
    static const char *const missing[] = {"", "", "", "b", "cd"};
    char instruction[64];
    if (!walk->is_own_page && simrng_below(random, 8) == 0) walk->compiled = g_canon_orders[1 + simrng_below(random, CANON_ORDERS - 1)];
    if (simrng_below(random, 8) == 0) walk->without = missing[simrng_below(random, sizeof missing / sizeof missing[0])];
    if (simrng_below(random, 5) == 0) return canon_undo(walk);
    canon_instruction(random, instruction);
    if (!canon_change(walk, instruction)) return false;
    return canon_remember(walk->back[walk->depth], walk->is_own_page);
}

static void canon_run(ctest_t *test, uint64_t seed, bool is_own_page) {
    static canon_walk walk;
    static simrng_t random;
    size_t failed = 0;
    simrng_seed(&random, seed);
    memset(&walk, 0, sizeof walk);
    walk.is_own_page = is_own_page;
    walk.without = "";
    walk.compiled = is_own_page ? NULL : g_canon_orders[CANON_ORDERS - 1];
    g_canon_count = 0;
    g_canon_twin = walk.back[0];
    for (size_t step = 0; step < CANON_STEPS && failed == 0; step++) {
        if (!canon_step(&random, &walk)) failed = step + 1;
    }
    if (failed != 0) CHECK_EQ_STR(test, walk.back[walk.depth], g_canon_twin);
    CHECK_EQ_U64(test, failed, 0);
}

static void t_two_texts_never_mean_one_page_and_undo_gives_the_text(ctest_t *test) {
    CHECK_EQ_U64(test, canon_make_orders(), 65);
    canon_run(test, 20261225, false);
    CHECK_EQ_U64(test, g_canon_count, CANON_TEXTS);
    canon_run(test, 7, true);
    CHECK(test, g_canon_count > 200);
}

static void t_two_ways_to_one_page_give_one_text(ctest_t *test) {
    static const char *const ways[][2] = {{"close b", "move c top a"}, {"move c top a", "close b"}};
    static char first[CANON_TEXT];
    for (size_t way = 0; way < 2; way++) {
        CHECK_EQ_U64(test, sheet_kit_apply(&(sheet_kit_try){.compiled = "a b c", .present = "", .instruction = ways[way][0]}), 0);
        (void)strcpy(first, sheet_kit_text());
        CHECK_EQ_U64(test, sheet_kit_apply(&(sheet_kit_try){.compiled = "a b c", .present = first, .instruction = ways[way][1]}), 0);
        CHECK_EQ_STR(test, sheet_kit_text(), "order c a\nclosed b");
    }
}

static void t_a_closed_block_in_the_order_or_among_the_added_is_no_sheet(ctest_t *test) {
    static const char *const bad[] = {"order a b\nclosed b", "closed b\nadded b", "order a\nclosed b\nadded b c"};
    static screensheet sheet;
    for (size_t index = 0; index < sizeof bad / sizeof bad[0]; index++) CHECK(test, !screensheet_read(&sheet, core_str_from_cstr(bad[index]), 1024));
    CHECK(test, screensheet_read(&sheet, core_str_from_cstr("order a\nclosed b\nadded c"), 1024));
}

CTEST_SUITE("screensheet_canon",
    { "two_texts_never_mean_one_page_and_undo_gives_the_text", t_two_texts_never_mean_one_page_and_undo_gives_the_text },
    { "two_ways_to_one_page_give_one_text", t_two_ways_to_one_page_give_one_text },
    { "a_closed_block_in_the_order_or_among_the_added_is_no_sheet", t_a_closed_block_in_the_order_or_among_the_added_is_no_sheet })
