#include <string.h>

#include "ctest/ctest.h"
#include "lib/sim/simrng/simrng.h"
#include "lib/view/layout/tests/layout_kit.h"

enum { CHANGES = 100000, SEED = 932, NAMES = 18, LEAST_OF_EACH = 400 };

typedef enum {
    CLOSE_IT = 0,
    SHARE_IT,
    ADD_IT,
    ADD_BESIDE,
    ADD_INTO,
    ADD_ON_SIDE,
    MOVE_ON_SIDE,
    MOVE_IT,
    SIZE_A_SIDE,
    FOLD_A_SIDE,
    WIDEN_A_TILE,
    MAKE_TILES,
    MAKE_TABS,
    OPEN_IT,
    PUT_ON_PHONE,
    TAKE_OFF_PHONE,
    VERBS
} random_verb;

static const char *const words[VERBS] = {"close", "share", "add",  "add",   "add",  "add",  "move",  "move",
                                         "side",  "side",  "tile", "tiles", "tabs", "open", "phone", "phone"};

typedef struct random_change {
    char text[LAYOUT_CHANGE_MAX + 1];
    uint8_t reserved[3];
    uint32_t verb;
    uint32_t panel;
} random_change;

static uint32_t below(simrng_t *random, uint32_t count) {
    return (uint32_t)simrng_below(random, count);
}

static void put_word(core_buf_t *text, const char *word) {
    if (core_buf_len(text) > 0) core_buf_put_char(text, ' ');
    core_buf_put_str(text, core_str_from_cstr(word));
}

static void put_name(core_buf_t *text, uint32_t panel) {
    core_buf_put(text, " panel_", strlen(" panel_"));
    core_buf_put_char(text, (char)('a' + (int)panel));
}

static void put_number(core_buf_t *text, uint32_t number) {
    core_buf_put_char(text, ' ');
    core_buf_put_u64(text, number);
}

static void put_place(core_buf_t *text, uint32_t verb, simrng_t *random) {
    static const char *const sides[] = {"left", "right", "top", "bottom"};
    bool into = verb == ADD_INTO || (verb > ADD_INTO && below(random, 3) == 0);
    put_word(text, into ? "into" : sides[below(random, 4)]);
    if (!into && below(random, NAMES) == 0) {
        put_word(text, ".");
        return;
    }
    put_name(text, below(random, NAMES));
    if (into) put_number(text, below(random, 5));
}

static void put_area(core_buf_t *text, simrng_t *random) {
    static const char *const areas[] = {"left", "right", "bottom"};
    put_word(text, areas[below(random, LAYOUT_SIDES_MAX)]);
}

static void put_without_panel(core_buf_t *text, uint32_t verb, simrng_t *random) {
    if (verb == SHARE_IT) {
        put_number(text, 1 + below(random, LAYOUT_GROUPS_MAX));
        put_number(text, below(random, LAYOUT_WHOLE + 1));
        return;
    }
    put_area(text, random);
    if (verb == SIZE_A_SIDE) put_number(text, below(random, LAYOUT_SIDE_MOST + 100));
    else put_word(text, below(random, 2) == 0 ? "fold" : "unfold");
}

static void put_after_panel(core_buf_t *text, uint32_t verb, simrng_t *random) {
    if (verb == ADD_BESIDE || verb == ADD_INTO || verb == MOVE_IT) put_place(text, verb, random);
    if (verb == WIDEN_A_TILE) put_number(text, 1 + below(random, LAYOUT_COLUMNS_MAX));
    if (verb == PUT_ON_PHONE) put_number(text, below(random, 3));
    if (verb == TAKE_OFF_PHONE) put_word(text, "-");
    if (verb != ADD_ON_SIDE && verb != MOVE_ON_SIDE) return;
    put_word(text, "side");
    put_area(text, random);
}

static bool make_change(random_change *change, simrng_t *random) {
    core_buf_t text;
    change->verb = below(random, VERBS);
    change->panel = below(random, NAMES);
    if (!core_buf_init(&text, change->text, sizeof change->text)) return false;
    put_word(&text, words[change->verb]);
    if (change->verb == SHARE_IT || change->verb == SIZE_A_SIDE || change->verb == FOLD_A_SIDE) {
        put_without_panel(&text, change->verb, random);
        return !core_buf_overflow(&text);
    }
    put_name(&text, change->panel);
    put_after_panel(&text, change->verb, random);
    return !core_buf_overflow(&text);
}

static uint32_t panels_of(const layout *tree) {
    uint32_t set = 0;
    for (uint32_t index = 0; index < tree->panel_count; index++) set |= 1u << (tree->panels[index].name[strlen("panel_")] - 'a');
    return set;
}

static uint32_t expected_after(const random_change *change, uint32_t panels) {
    if (change->verb == CLOSE_IT) return panels & ~(1u << change->panel);
    return change->verb >= ADD_IT && change->verb <= ADD_ON_SIDE ? panels | 1u << change->panel : panels;
}

static bool one_step(layout *tree, const random_change *change, uint32_t *accepted) {
    static layout spare;
    static layout before;
    uint32_t panels = panels_of(tree);
    before = *tree;
    if (layout_change(tree, core_str_from_cstr(change->text), &spare) != LAYOUT_OK) return memcmp(tree, &before, sizeof before) == 0;
    accepted[change->verb]++;
    return panels_of(tree) == expected_after(change, panels) && layout_read(&spare, core_str_from_cstr(layout_kit_write(tree))) == LAYOUT_OK &&
           memcmp(tree, &spare, sizeof spare) == 0;
}

static void t_100000_changes_keep_the_layout_whole(ctest_t *test) {
    static layout tree;
    static random_change change;
    uint32_t accepted[VERBS] = {0};
    simrng_t random;
    uint32_t good = 0;
    simrng_seed(&random, SEED);
    CHECK_EQ_I64(test, kit_read(&tree, "tabs(panel_a)"), LAYOUT_OK);
    while (good < CHANGES && make_change(&change, &random) && one_step(&tree, &change, accepted)) good++;
    CHECK_EQ_U64(test, good, CHANGES);
    if (good < CHANGES) CHECK_EQ_STR(test, change.text, layout_kit_write(&tree));
    for (uint32_t verb = 0; verb < VERBS; verb++) CHECK(test, accepted[verb] >= LEAST_OF_EACH);
}

CTEST_SUITE("layout_random", {"100000_changes_keep_the_layout_whole", t_100000_changes_keep_the_layout_whole})
