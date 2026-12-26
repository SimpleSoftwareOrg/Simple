#include <stddef.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/sim/simrng/simrng.h"
#include "lib/view/screensheet/tests/sheet_kit.h"

enum { WAYS_TEXT = 1024, WAYS_LINE = 64, WAYS_BLOCKS = 8, WAYS_STEPS = 6000 };

typedef struct ways_named {
    const char *words;
    const char *head;
    const char *tail;
} ways_named;

typedef struct ways_row {
    sheet_kit_try how;
    const char *sentence;
} ways_row;

static const ways_named ways_all[] = {
    {"Close one first.", "close ", ""},
    {"Close a block first.", "close ", ""},
    {"Close one of them first.", "close ", ""},
    {"Take back some settings first.", "set ", " rows standard"},
    {"Take back some settings first.", "set ", " show standard"},
    {"Take back some settings first.", "size ", " standard"},
    {"settings of your own. Set one of them to standard first.", "set ", " rows standard"},
    {"widths of your own. Set one of them to standard first.", "size ", " standard"},
    {"Add one of them again first.", "add ", ""},
    {"Use \"size NAME half\"", "size ", " half"},
    {"Send \"standard\" to begin again.", "standard", NULL},
    {"\"standard\" work", "standard", NULL},
    {"Only \"undo\"", "undo", NULL},
};

static const char ways_40_closed[] = "closed n00 n01 n02 n03 n04 n05 n06 n07 n08 n09 n10 n11 n12 n13 n14 n15 n16 n17 n18 n19 "
                                     "n20 n21 n22 n23 n24 n25 n26 n27 n28 n29 n30 n31 n32 n33 n34 n35 n36 n37 n38 n39";
static const char ways_32_sets[] =
    "set a rows 9;set a show line;set b rows 9;set b show line;set c rows 9;set c show line;set d rows 9;set d show line;"
    "set e rows 9;set e show line;set f rows 9;set f show line;set g rows 9;set g show line;set h rows 9;set h show line;"
    "set i rows 9;set i show line;set j rows 9;set j show line;set k rows 9;set k show line;set l rows 9;set l show line;"
    "set m rows 9;set m show line;set n rows 9;set n show line;set o rows 9;set o show line;set p rows 9;set p show line";
static char g_ways_said[WAYS_TEXT];
static size_t g_ways_walked;

static bool ways_done(const sheet_kit_try *how, const char *head, const char *name, const char *tail) {
    char line[WAYS_LINE];
    sheet_kit_try trial = *how;
    (void)strcpy(line, head);
    (void)strcat(line, name);
    (void)strcat(line, tail);
    trial.instruction = line;
    return sheet_kit_apply(&trial) == 0;
}

static bool ways_taken(const sheet_kit_try *how, const ways_named *way) {
    if (way->tail == NULL) return ways_done(how, way->head, "", "");
    for (size_t index = 0; sheet_kit_block(index) != NULL; index++) {
        if (ways_done(how, way->head, sheet_kit_block(index), way->tail)) return true;
    }
    return false;
}

static bool ways_move_is_taken(const sheet_kit_try *how) {
    char name[WAYS_LINE] = "";
    if (strstr(g_ways_said, "Use move") == NULL) return true;
    size_t length = strcspn(g_ways_said + 1, "\"");
    if (length >= sizeof name) return false;
    memcpy(name, g_ways_said + 1, length);
    return ways_done(how, "move ", name, " top .") || ways_done(how, "move ", name, " bottom .");
}

static bool ways_hold(const sheet_kit_try *how) {
    size_t count = sizeof ways_all / sizeof ways_all[0];
    (void)strcpy(g_ways_said, sheet_kit_sentence());
    for (size_t index = 0; index < count; index++) {
        const char *words = ways_all[index].words;
        if (strstr(g_ways_said, words) == NULL) continue;
        bool is_taken = ways_taken(how, &ways_all[index]);
        while (index + 1 < count && strcmp(ways_all[index + 1].words, words) == 0) {
            index++;
            is_taken = is_taken || ways_taken(how, &ways_all[index]);
        }
        if (!is_taken) return false;
        g_ways_walked++;
    }
    return ways_move_is_taken(how);
}

static void ways_rows_hold(ctest_t *test, const ways_row *rows, size_t count) {
    for (size_t index = 0; index < count; index++) {
        CHECK(test, sheet_kit_apply(&rows[index].how) != 0);
        CHECK_EQ_STR(test, sheet_kit_sentence(), rows[index].sentence);
        CHECK(test, ways_hold(&rows[index].how));
    }
}

static void t_a_way_named_for_a_full_page_or_text_is_accepted(ctest_t *test) {
    static const ways_row rows[] = {
        {{.compiled = "a b", .present = "", .instruction = "add a top ."}, "\"a\" is on this page already. Use move to give it another place."},
        {{.compiled = "a", .present = "order a", .instruction = "add a top ."}, "\"a\" is on this page already."},
        {{.compiled = "a b", .present = "", .instruction = "left a"}, "Side by side comes later. Use \"size NAME half\" for width."},
        {{.compiled = "a b c", .present = "", .instruction = "add x", .most = 3}, "This page would have more than 3 blocks. Close one first."},
        {{.compiled = "a b c", .present = ways_40_closed, .instruction = "add x", .most = 3},
         "This page would have more than 3 blocks. Send \"standard\" to begin again."},
        {{.compiled = "a", .present = "", .instruction = "add x", .most = 1}, "This page would have more than 1 blocks."},
        {{.compiled = "a", .present = "set a rows 9", .instruction = "size a half", .sheet_max = 12},
         "This arrangement is too long to keep. Take back some settings first."},
        {{.compiled = "a", .present = "order a x;added x", .instruction = "size a half", .sheet_max = 19},
         "This arrangement is too long to keep. Close a block first."},
        {{.compiled = "a b", .present = "closed b", .instruction = "size a half", .sheet_max = 8},
         "This arrangement is too long to keep. Send \"standard\" to begin again."},
        {{.compiled = "a", .without = "x", .present = "order x a;added x", .instruction = "size a half", .sheet_max = 19},
         "This arrangement is too long to keep. Close a block first."},
        {{.compiled = "a b c", .present = "closed c", .instruction = "size a half", .sheet_max = 10},
         "This arrangement is too long to keep. Send \"standard\" to begin again."},
        {{.is_own_page = true, .present = "order a;added a", .instruction = "size a half", .sheet_max = 15}, "This arrangement is too long to keep."},
    };
    ways_rows_hold(test, rows, sizeof rows / sizeof rows[0]);
}

static void t_a_way_named_for_a_full_count_is_accepted(ctest_t *test) {
    static const char twelve[] = "added a b c d e f g h i j k l";
    static const char sizes[] = "size n00 half;size n01 half;size n02 half;size n03 half;size n04 half;size n05 half;size n06 half;size n07 half;"
                                "size n08 half;size n09 half;size n10 half;size n11 half;size n12 half;size n13 half;size n14 half;size n15 half;"
                                "size n16 half;size n17 half;size n18 half;size n19 half;size n20 half;size n21 half;size n22 half;size n23 half;"
                                "size n24 half;size n25 half;size n26 half;size n27 half;size n28 half;size n29 half;size n30 half;size n31 half;"
                                "size n32 half;size n33 half;size n34 half;size n35 half;size n36 half;size n37 half;size n38 half;size n39 half";
    static const ways_row rows[] = {
        {{.compiled = "a b c", .present = ways_40_closed, .instruction = "close a"},
         "This page keeps at most 40 closed blocks. Add one of them again first."},
        {{.compiled = "a b c", .present = ways_40_closed, .instruction = "close a", .most = 3},
         "This page keeps at most 40 closed blocks. Send \"standard\" to begin again."},
        {{.compiled = "n00", .present = twelve, .instruction = "add x", .most = 40}, "This page keeps at most 12 added blocks. Close one of them first."},
        {{.compiled = "n00", .without = "abcdefghijkl", .present = twelve, .instruction = "add x"},
         "This page keeps at most 12 added blocks. Close one of them first."},
        {{.compiled = "n00", .present = ways_32_sets, .instruction = "set n00 rows 9"},
         "This page keeps at most 32 settings of your own. Set one of them to standard first."},
        {{.compiled = "n00", .without = "abcdefghijklmnop", .present = ways_32_sets, .instruction = "set n00 rows 9"},
         "This page keeps at most 32 settings of your own. Set one of them to standard first."},
        {{.compiled = "a", .present = sizes, .instruction = "size a half"},
         "This page keeps at most 40 widths of your own. Set one of them to standard first."},
    };
    ways_rows_hold(test, rows, sizeof rows / sizeof rows[0]);
}

static void t_a_way_named_for_a_newer_sheet_is_accepted(ctest_t *test) {
    static const char bad[] = "size a quarter";
    static const ways_row rows[] = {
        {{.compiled = "a", .present = bad, .before = "size a half", .instruction = "size a full"},
         "This page holds settings of a newer version. Only \"undo\" and \"standard\" work just now."},
        {{.compiled = "a", .present = bad, .instruction = "size a full"}, "This page holds settings of a newer version. Only \"standard\" works just now."},
        {{.is_own_page = true, .present = bad, .before = "order a;added a", .instruction = "size a full"},
         "This page holds settings of a newer version. Only \"undo\" works just now."},
        {{.is_own_page = true, .present = bad, .instruction = "size a full"}, "This page holds settings of a newer version."},
    };
    ways_rows_hold(test, rows, sizeof rows / sizeof rows[0]);
}

static void ways_make_line(simrng_t *random, char *line) {
    static const char *const heads[] = {"move ", "add ", "add ", "close ", "set ", "set ", "size "};
    static const char *const tails[] = {" top .", "", " top a", "", " rows 15", " show line", " half"};
    size_t kind = simrng_below(random, sizeof heads / sizeof heads[0]);
    (void)strcpy(line, heads[kind]);
    (void)strcat(line, sheet_kit_block(simrng_below(random, WAYS_BLOCKS)));
    (void)strcat(line, tails[kind]);
}

static void ways_make_world(simrng_t *random, sheet_kit_try *how, char *present) {
    static const char *const pages[] = {"a", "a b c", "h g f e d c b a", "d a", "b c d e f"};
    static const char *const missing[] = {"", "", "a", "bcd"};
    how->compiled = pages[simrng_below(random, sizeof pages / sizeof pages[0])];
    how->without = missing[simrng_below(random, sizeof missing / sizeof missing[0])];
    how->most = (1 + simrng_below(random, 5)) & UINT8_MAX;
    how->sheet_max = 20 + simrng_below(random, 80);
    how->is_own_page = simrng_below(random, 3) == 0;
    (void)strcpy(present, how->is_own_page ? "order a;added a" : "");
}

static void t_every_way_a_random_refusal_names_is_accepted(ctest_t *test) {
    static char present[WAYS_TEXT];
    static simrng_t random;
    char line[WAYS_LINE];
    sheet_kit_try how = {.present = present, .instruction = line};
    size_t failed = 0;
    simrng_seed(&random, 20261225);
    g_ways_walked = 0;
    CHECK_EQ_U64(test, sheet_kit_shown(&(sheet_kit_page){.compiled = "a"})[0], 'a');
    for (size_t step = 0; step < WAYS_STEPS && failed == 0; step++) {
        if (step % 30 == 0) ways_make_world(&random, &how, present);
        ways_make_line(&random, line);
        bool is_done = sheet_kit_apply(&how) == 0;
        if (is_done) (void)strcpy(present, sheet_kit_out());
        if (!is_done && !ways_hold(&how)) failed = step + 1;
    }
    if (failed != 0) CHECK_EQ_STR(test, present, g_ways_said);
    CHECK_EQ_U64(test, failed, 0);
    CHECK(test, g_ways_walked > 500);
}

CTEST_SUITE("screensheet_ways",
    { "a_way_named_for_a_full_page_or_text_is_accepted", t_a_way_named_for_a_full_page_or_text_is_accepted },
    { "a_way_named_for_a_full_count_is_accepted", t_a_way_named_for_a_full_count_is_accepted },
    { "a_way_named_for_a_newer_sheet_is_accepted", t_a_way_named_for_a_newer_sheet_is_accepted },
    { "every_way_a_random_refusal_names_is_accepted", t_every_way_a_random_refusal_names_is_accepted })
