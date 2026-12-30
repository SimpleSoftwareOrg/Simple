#include <stdio.h>
#include <string.h>

#include "apps/club/screens/clubd_screens.h"
#include "ctest/ctest.h"
#include "lib/fmt/jdom/jdom.h"
#include "lib/mod/screenbook/catalog/screenbook_book.h"
#include "lib/view/screendiff/screendiff.h"

enum { SILENT_TEXT_BYTES = SCREENBOOK_TEXT_BYTES * 2, SILENT_ROOM_BYTES = 1048576, SILENT_WHY_BYTES = 4096 };
enum { SILENT_DEPTH = JSON_MAX_DEPTH + 2, SILENT_LANES = 6, SILENT_LANES_LEFT_OUT = 24 };

typedef enum { SILENT_DROP = 0, SILENT_SWAP, SILENT_TWICE, SILENT_CUTS } silent_kind;

typedef struct silent_lane {
    uint32_t first;
    uint32_t step;
    silent_kind kind;
} silent_lane;

typedef struct silent_step {
    const json_value_t *node;
    core_str_t key;
    size_t next;
    size_t swapped;
    bool again;
    uint8_t reserved[7];
} silent_step;

typedef struct silent_cut {
    uint32_t seen;
    uint32_t wanted;
    silent_kind kind;
    bool done;
    bool nothing;
    uint8_t reserved[2];
    core_str_t above;
    core_str_t key;
} silent_cut;

typedef struct silent_work {
    core_buf_t out;
    silent_cut cut;
    silent_step steps[SILENT_DEPTH];
    uint32_t depth;
    uint8_t reserved[4];
} silent_work;

static char silent_text[SILENT_TEXT_BYTES];
static char silent_sides[2][SILENT_TEXT_BYTES];
static char silent_why[SILENT_WHY_BYTES];
static _Alignas(CORE_ARENA_MAX_ALIGN) unsigned char silent_room[SILENT_ROOM_BYTES];
static _Alignas(CORE_ARENA_MAX_ALIGN) unsigned char silent_tree[SILENT_ROOM_BYTES];
static screendiff silent_found;
static silent_work silent_now;

static bool silent_empty(const json_value_t *value) {
    core_str_t text = {0};
    bool flag = false;
    if (json_get_bool(value, &flag)) return !flag;
    if (json_get_str(value, &text)) return text.len == 0;
    return json_type(value) != JSON_NUMBER && json_len(value) == 0;
}

static bool silent_alike(const json_value_t *one, const json_value_t *other) {
    core_buf_t outs[2];
    CORE_BUF_START(&outs[0], silent_sides[0]);
    CORE_BUF_START(&outs[1], silent_sides[1]);
    return json_write(&outs[0], one) && json_write(&outs[1], other) && core_str_eq(core_buf_str(&outs[0]), core_buf_str(&outs[1]));
}

static bool silent_hit(silent_cut *cut, silent_kind kind, const silent_step *step) {
    if (cut->kind != kind) return false;
    bool hit = cut->seen == cut->wanted;
    cut->seen++;
    if (!hit) return false;
    cut->done = true;
    cut->above = step->key;
    cut->key = json_key_at(step->node, step->next);
    return true;
}

static size_t silent_place(silent_cut *cut, silent_step *step) {
    size_t place = step->next;
    bool list = json_type(step->node) == JSON_ARRAY;
    if (step->swapped > 0) {
        step->swapped = 0;
        return place - 1;
    }
    if (list && place + 1 < json_len(step->node) && silent_hit(cut, SILENT_SWAP, step)) {
        cut->nothing = silent_alike(json_at(step->node, place), json_at(step->node, place + 1));
        step->swapped = 1;
        return place + 1;
    }
    if (list && !step->again && silent_hit(cut, SILENT_TWICE, step)) {
        step->again = true;
        step->next--;
    }
    return place;
}

static void silent_open(silent_work *work, const json_value_t *node, core_str_t key) {
    json_type_t type = json_type(node);
    if (type != JSON_OBJECT && type != JSON_ARRAY) {
        if (!json_write(&work->out, node)) core_buf_put_str(&work->out, core_str_from_cstr("null"));
        return;
    }
    core_buf_put_char(&work->out, type == JSON_OBJECT ? '{' : '[');
    work->steps[work->depth] = (silent_step){.node = node, .key = key};
    work->depth++;
}

static void silent_member(silent_work *work, silent_step *step, size_t place) {
    core_str_t key = json_key_at(step->node, place);
    core_str_t written = core_buf_str(&work->out);
    char last = written.ptr[written.len - 1];
    if (last != '{' && last != '[') core_buf_put_char(&work->out, ',');
    if (key.len > 0) {
        core_buf_put_char(&work->out, '"');
        core_buf_put_str(&work->out, key);
        core_buf_put_str(&work->out, core_str_from_cstr("\":"));
    }
    silent_open(work, json_at(step->node, place), key.len > 0 ? key : step->key);
}

static void silent_write(silent_work *work, const json_value_t *root) {
    CORE_BUF_START(&work->out, silent_text);
    work->depth = 0;
    silent_open(work, root, (core_str_t){0});
    while (work->depth > 0) {
        silent_step *step = &work->steps[work->depth - 1];
        if (step->next == json_len(step->node)) {
            core_buf_put_char(&work->out, json_type(step->node) == JSON_OBJECT ? '}' : ']');
            work->depth--;
            continue;
        }
        if (step->swapped == 0 && silent_hit(&work->cut, SILENT_DROP, step)) {
            work->cut.nothing = silent_empty(json_at(step->node, step->next));
            step->next++;
            continue;
        }
        size_t place = silent_place(&work->cut, step);
        step->next++;
        silent_member(work, step, place);
    }
}

static bool silent_no_change(const silent_cut *cut) {
    static const char *const parts[] = {"document", "narrow", "pressed"};
    static const char *const of_the_tool[] = {"family", "pages", "needs_place", "weight"};
    if (cut->nothing) return true;
    for (size_t index = 0; index < sizeof parts / sizeof parts[0]; index++) {
        if (cut->kind == SILENT_SWAP && core_str_eq(cut->above, core_str_from_cstr(parts[index]))) return true;
    }
    for (size_t index = 0; index < sizeof of_the_tool / sizeof of_the_tool[0]; index++) {
        if (core_str_eq(cut->key, core_str_from_cstr(of_the_tool[index]))) return true;
    }
    return false;
}

static bool silent_told(const screenbook_name *name, core_str_t before) {
    core_str_t after = core_buf_str(&silent_now.out);
    const screendiff_ask ask = {.before = before, .after = after, .page = name->kind == SCREENBOOK_PAGE};
    const clubd_screens_change change = {.name = name->name, .text = after, .kind = name->kind};
    core_arena_t arena;
    core_buf_t why;
    CORE_ARENA_START(&arena, silent_room);
    CORE_BUF_START(&why, silent_why);
    if (screendiff_read(&ask, &arena, &silent_found) && silent_found.count > 0) return true;
    return silent_no_change(&silent_now.cut) || !clubd_screens_check(&change, &why);
}

static uint32_t silent_cuts(const screenbook_name *name, core_str_t text, const silent_lane *lane) {
    const json_value_t *root = NULL;
    core_arena_t arena;
    uint32_t silent = 0;
    CORE_ARENA_START(&arena, silent_tree);
    if (json_parse(&arena, text, NULL, (json_output_t){&root, NULL}) != JSON_OK) return 1;
    silent_now.cut.done = true;
    for (uint32_t wanted = lane->first; silent_now.cut.done; wanted += lane->step) {
        silent_now.cut = (silent_cut){.kind = lane->kind, .wanted = wanted};
        silent_write(&silent_now, root);
        if (!silent_now.cut.done || silent_told(name, text)) continue;
        (void)printf("nothing is said of %.30s in %.30s\n", name->name.ptr, silent_now.cut.above.len > 0 ? silent_now.cut.above.ptr : "the document");
        silent++;
    }
    return silent;
}

static void silent_blocks(ctest_t *test, const silent_lane *lane) {
    screenbook_name name = {.kind = SCREENBOOK_BLOCK};
    core_str_t text = {0};
    for (uint32_t index = 0; clubd_screens_standard_at(SCREENBOOK_BLOCK, index, &name.name, &text); index++) {
        CHECK_EQ_U64(test, silent_cuts(&name, text, lane), 0);
    }
}

static void t_what_a_page_loses_is_told(ctest_t *test) {
    screenbook_name name = {.kind = SCREENBOOK_PAGE};
    core_str_t text = {0};
    for (uint32_t index = 0; clubd_screens_standard_at(SCREENBOOK_PAGE, index, &name.name, &text); index++) {
        for (uint32_t cut = SILENT_DROP; cut < SILENT_CUTS; cut++) {
            CHECK_EQ_U64(test, silent_cuts(&name, text, &(silent_lane){.step = 1, .kind = (silent_kind)cut}), 0);
        }
    }
}

static void t_left_out_0(ctest_t *test) {
    silent_blocks(test, &(silent_lane){.first = 0, .step = SILENT_LANES_LEFT_OUT, .kind = SILENT_DROP});
}

static void t_left_out_1(ctest_t *test) {
    silent_blocks(test, &(silent_lane){.first = 1, .step = SILENT_LANES_LEFT_OUT, .kind = SILENT_DROP});
}

static void t_left_out_2(ctest_t *test) {
    silent_blocks(test, &(silent_lane){.first = 2, .step = SILENT_LANES_LEFT_OUT, .kind = SILENT_DROP});
}

static void t_left_out_3(ctest_t *test) {
    silent_blocks(test, &(silent_lane){.first = 3, .step = SILENT_LANES_LEFT_OUT, .kind = SILENT_DROP});
}

static void t_left_out_4(ctest_t *test) {
    silent_blocks(test, &(silent_lane){.first = 4, .step = SILENT_LANES_LEFT_OUT, .kind = SILENT_DROP});
}

static void t_left_out_5(ctest_t *test) {
    silent_blocks(test, &(silent_lane){.first = 5, .step = SILENT_LANES_LEFT_OUT, .kind = SILENT_DROP});
}

static void t_left_out_6(ctest_t *test) {
    silent_blocks(test, &(silent_lane){.first = 6, .step = SILENT_LANES_LEFT_OUT, .kind = SILENT_DROP});
}

static void t_left_out_7(ctest_t *test) {
    silent_blocks(test, &(silent_lane){.first = 7, .step = SILENT_LANES_LEFT_OUT, .kind = SILENT_DROP});
}

static void t_left_out_8(ctest_t *test) {
    silent_blocks(test, &(silent_lane){.first = 8, .step = SILENT_LANES_LEFT_OUT, .kind = SILENT_DROP});
}

static void t_left_out_9(ctest_t *test) {
    silent_blocks(test, &(silent_lane){.first = 9, .step = SILENT_LANES_LEFT_OUT, .kind = SILENT_DROP});
}

static void t_left_out_10(ctest_t *test) {
    silent_blocks(test, &(silent_lane){.first = 10, .step = SILENT_LANES_LEFT_OUT, .kind = SILENT_DROP});
}

static void t_left_out_11(ctest_t *test) {
    silent_blocks(test, &(silent_lane){.first = 11, .step = SILENT_LANES_LEFT_OUT, .kind = SILENT_DROP});
}

static void t_left_out_12(ctest_t *test) {
    silent_blocks(test, &(silent_lane){.first = 12, .step = SILENT_LANES_LEFT_OUT, .kind = SILENT_DROP});
}

static void t_left_out_13(ctest_t *test) {
    silent_blocks(test, &(silent_lane){.first = 13, .step = SILENT_LANES_LEFT_OUT, .kind = SILENT_DROP});
}

static void t_left_out_14(ctest_t *test) {
    silent_blocks(test, &(silent_lane){.first = 14, .step = SILENT_LANES_LEFT_OUT, .kind = SILENT_DROP});
}

static void t_left_out_15(ctest_t *test) {
    silent_blocks(test, &(silent_lane){.first = 15, .step = SILENT_LANES_LEFT_OUT, .kind = SILENT_DROP});
}

static void t_left_out_16(ctest_t *test) {
    silent_blocks(test, &(silent_lane){.first = 16, .step = SILENT_LANES_LEFT_OUT, .kind = SILENT_DROP});
}

static void t_left_out_17(ctest_t *test) {
    silent_blocks(test, &(silent_lane){.first = 17, .step = SILENT_LANES_LEFT_OUT, .kind = SILENT_DROP});
}

static void t_left_out_18(ctest_t *test) {
    silent_blocks(test, &(silent_lane){.first = 18, .step = SILENT_LANES_LEFT_OUT, .kind = SILENT_DROP});
}

static void t_left_out_19(ctest_t *test) {
    silent_blocks(test, &(silent_lane){.first = 19, .step = SILENT_LANES_LEFT_OUT, .kind = SILENT_DROP});
}

static void t_left_out_20(ctest_t *test) {
    silent_blocks(test, &(silent_lane){.first = 20, .step = SILENT_LANES_LEFT_OUT, .kind = SILENT_DROP});
}

static void t_left_out_21(ctest_t *test) {
    silent_blocks(test, &(silent_lane){.first = 21, .step = SILENT_LANES_LEFT_OUT, .kind = SILENT_DROP});
}

static void t_left_out_22(ctest_t *test) {
    silent_blocks(test, &(silent_lane){.first = 22, .step = SILENT_LANES_LEFT_OUT, .kind = SILENT_DROP});
}

static void t_left_out_23(ctest_t *test) {
    silent_blocks(test, &(silent_lane){.first = 23, .step = SILENT_LANES_LEFT_OUT, .kind = SILENT_DROP});
}

static void t_exchanged_0(ctest_t *test) {
    silent_blocks(test, &(silent_lane){.first = 0, .step = SILENT_LANES, .kind = SILENT_SWAP});
}

static void t_exchanged_1(ctest_t *test) {
    silent_blocks(test, &(silent_lane){.first = 1, .step = SILENT_LANES, .kind = SILENT_SWAP});
}

static void t_exchanged_2(ctest_t *test) {
    silent_blocks(test, &(silent_lane){.first = 2, .step = SILENT_LANES, .kind = SILENT_SWAP});
}

static void t_exchanged_3(ctest_t *test) {
    silent_blocks(test, &(silent_lane){.first = 3, .step = SILENT_LANES, .kind = SILENT_SWAP});
}

static void t_exchanged_4(ctest_t *test) {
    silent_blocks(test, &(silent_lane){.first = 4, .step = SILENT_LANES, .kind = SILENT_SWAP});
}

static void t_exchanged_5(ctest_t *test) {
    silent_blocks(test, &(silent_lane){.first = 5, .step = SILENT_LANES, .kind = SILENT_SWAP});
}

static void t_twice_0(ctest_t *test) {
    silent_blocks(test, &(silent_lane){.first = 0, .step = SILENT_LANES, .kind = SILENT_TWICE});
}

static void t_twice_1(ctest_t *test) {
    silent_blocks(test, &(silent_lane){.first = 1, .step = SILENT_LANES, .kind = SILENT_TWICE});
}

static void t_twice_2(ctest_t *test) {
    silent_blocks(test, &(silent_lane){.first = 2, .step = SILENT_LANES, .kind = SILENT_TWICE});
}

static void t_twice_3(ctest_t *test) {
    silent_blocks(test, &(silent_lane){.first = 3, .step = SILENT_LANES, .kind = SILENT_TWICE});
}

static void t_twice_4(ctest_t *test) {
    silent_blocks(test, &(silent_lane){.first = 4, .step = SILENT_LANES, .kind = SILENT_TWICE});
}

static void t_twice_5(ctest_t *test) {
    silent_blocks(test, &(silent_lane){.first = 5, .step = SILENT_LANES, .kind = SILENT_TWICE});
}

CTEST_SUITE("clubd_screens_silent", {"what_a_page_loses_is_told", t_what_a_page_loses_is_told},
            {"left_out_0", t_left_out_0}, {"left_out_1", t_left_out_1}, {"left_out_2", t_left_out_2}, {"left_out_3", t_left_out_3},
            {"left_out_4", t_left_out_4}, {"left_out_5", t_left_out_5}, {"left_out_6", t_left_out_6}, {"left_out_7", t_left_out_7},
            {"left_out_8", t_left_out_8}, {"left_out_9", t_left_out_9}, {"left_out_10", t_left_out_10}, {"left_out_11", t_left_out_11},
            {"left_out_12", t_left_out_12}, {"left_out_13", t_left_out_13}, {"left_out_14", t_left_out_14}, {"left_out_15", t_left_out_15},
            {"left_out_16", t_left_out_16}, {"left_out_17", t_left_out_17}, {"left_out_18", t_left_out_18}, {"left_out_19", t_left_out_19},
            {"left_out_20", t_left_out_20}, {"left_out_21", t_left_out_21}, {"left_out_22", t_left_out_22}, {"left_out_23", t_left_out_23},
            {"exchanged_0", t_exchanged_0}, {"exchanged_1", t_exchanged_1}, {"exchanged_2", t_exchanged_2}, {"exchanged_3", t_exchanged_3},
            {"exchanged_4", t_exchanged_4}, {"exchanged_5", t_exchanged_5}, {"twice_0", t_twice_0}, {"twice_1", t_twice_1},
            {"twice_2", t_twice_2}, {"twice_3", t_twice_3}, {"twice_4", t_twice_4}, {"twice_5", t_twice_5})
