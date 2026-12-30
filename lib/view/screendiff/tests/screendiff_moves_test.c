#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/view/screendiff/tests/screendiff_kit.h"

enum { MOVES_MOST = 5, MOVES_ALL = MOVES_MOST + 1, MOVES_TEXT = 512, MOVES_LINE = 96, MOVES_PARTS = 5 };

typedef struct moves_order {
    char names[MOVES_ALL + 1];
    uint32_t count;
} moves_order;

typedef struct moves_line {
    moves_order before;
    moves_order after;
    char moved[MOVES_ALL + 1];
    char name;
} moves_line;

static const screendiff_kit_whole moves_page = {.head = "{'name':'nights','title':'Nights','blocks':[", .tail = "]}", .page = true};
static const char *const moves_places[MOVES_ALL] = {"first", "second", "third", "fourth", "fifth", "sixth"};

static const char *moves_told(const char *before, const char *after) {
    return screendiff_kit_member(&moves_page, before, after);
}

static uint32_t moves_find(const moves_order *order, char name) {
    uint32_t place = 0;
    while (place < order->count && order->names[place] != name) place++;
    return place;
}

static bool moves_has(const moves_order *order, char name) {
    return moves_find(order, name) < order->count;
}

static bool moves_above(const moves_order *order, char one, char other) {
    return moves_find(order, one) < moves_find(order, other);
}

static void moves_put(moves_order *order, uint32_t place, char name) {
    memmove(order->names + place + 1, order->names + place, order->count - place);
    order->names[place] = name;
    order->count++;
}

static void moves_drop(moves_order *order, uint32_t place) {
    memmove(order->names + place, order->names + place + 1, order->count - place);
    order->count--;
}

static void moves_write(const moves_order *order, char text[MOVES_TEXT]) {
    size_t used = 0;
    text[0] = '\0';
    for (uint32_t place = 0; place < order->count; place++) {
        int written = snprintf(text + used, MOVES_TEXT - used, "%s{'block':'%c'}", place > 0 ? "," : "", order->names[place]);
        used += written > 0 ? (size_t)written : 0;
    }
}

static bool moves_rises(const moves_order *before, const moves_order *after, uint32_t chosen) {
    uint32_t least = 0;
    for (uint32_t place = 0; place < after->count; place++) {
        uint32_t was = moves_find(before, after->names[place]);
        if ((chosen >> place & 1) == 0) continue;
        if (was == before->count || was + 1 <= least) return false;
        least = was + 1;
    }
    return true;
}

static uint32_t moves_fewest(const moves_order *before, const moves_order *after) {
    uint32_t shared = 0;
    uint32_t most = 0;
    for (uint32_t place = 0; place < after->count; place++) shared += moves_has(before, after->names[place]) ? 1 : 0;
    for (uint32_t chosen = 0; chosen < 1U << after->count; chosen++) {
        uint32_t size = (uint32_t)__builtin_popcount(chosen);
        if (size > most && moves_rises(before, after, chosen)) most = size;
    }
    return shared - most;
}

static uint32_t moves_own_place(const moves_line *line, const moves_order *order) {
    uint32_t above = 0;
    for (uint32_t place = 0; order->names[place] != line->name; place++) {
        char other = order->names[place];
        above += moves_has(&line->before, other) && moves_has(&line->after, other) && strchr(line->moved, other) == NULL ? 1 : 0;
    }
    return above;
}

static bool moves_says(const char *words, char name, const char *const parts[MOVES_PARTS]) {
    char wanted[MOVES_LINE];
    (void)snprintf(wanted, sizeof wanted, "\"%c\" %s%s%s%s%s", name, parts[0], parts[1], parts[2], parts[3], parts[4]);
    return strcmp(words, wanted) == 0;
}

static bool moves_edge_holds(const moves_line *line, const char *words, const char *edge) {
    uint32_t was = moves_find(&line->before, line->name);
    bool counted = was == moves_own_place(line, &line->before);
    if (!counted) return moves_says(words, line->name, (const char *const[]){"moves to the ", edge, ".", "", ""});
    return was != moves_find(&line->after, line->name) &&
           moves_says(words, line->name, (const char *const[]){"moves to the ", edge, " (was ", moves_places[was], ")."});
}

static bool moves_numbers_hold(const moves_line *line, const char *words) {
    uint32_t was = moves_find(&line->before, line->name);
    uint32_t now = moves_find(&line->after, line->name);
    if (now == 0) return moves_edge_holds(line, words, "top");
    if (now + 1 == line->after.count) return moves_edge_holds(line, words, "end");
    if (was == now || was != moves_own_place(line, &line->before) || now != moves_own_place(line, &line->after)) return false;
    return moves_says(words, line->name, (const char *const[]){"moves to ", moves_places[now], " place (was ", moves_places[was], ")."});
}

static bool moves_beside_holds(const moves_line *line, const char *words) {
    for (uint32_t place = 0; place < line->after.count; place++) {
        const char other[2] = {line->after.names[place], '\0'};
        if (other[0] == line->name || !moves_has(&line->before, other[0])) continue;
        bool was = moves_above(&line->before, line->name, other[0]);
        bool now = moves_above(&line->after, line->name, other[0]);
        if (was != now && moves_says(words, line->name, (const char *const[]){now ? "stands before \"" : "stands after \"", other, "\" now.", "", ""})) {
            return true;
        }
    }
    return false;
}

static uint32_t moves_marked(moves_line *line) {
    uint32_t count = 0;
    for (uint32_t place = 0; place < line->after.count; place++) {
        if (screendiff_kit_found.entries[place] != SCREENDIFF_MOVED) continue;
        line->moved[count] = line->after.names[place];
        count++;
    }
    line->moved[count] = '\0';
    return count;
}

static bool moves_turned_is_told(const moves_line *line) {
    for (uint32_t one = 0; one < line->after.count; one++) {
        for (uint32_t other = one + 1; other < line->after.count; other++) {
            const char names[2] = {line->after.names[one], line->after.names[other]};
            if (!moves_has(&line->before, names[0]) || !moves_has(&line->before, names[1])) continue;
            if (moves_above(&line->before, names[0], names[1])) continue;
            if (strchr(line->moved, names[0]) == NULL && strchr(line->moved, names[1]) == NULL) return false;
        }
    }
    return true;
}

static bool moves_line_holds(moves_line *line, uint32_t index) {
    char words[MOVES_LINE];
    core_str_t said = screendiff_words(&screendiff_kit_found, index);
    (void)snprintf(words, sizeof words, "%.*s", (int)said.len, said.ptr);
    line->name = words[1];
    if (strchr(line->moved, line->name) != NULL) return moves_numbers_hold(line, words) || moves_beside_holds(line, words);
    return strstr(words, "is new on the page") != NULL || strstr(words, "no longer on the page") != NULL;
}

static bool moves_hold(const moves_order *before, const moves_order *after) {
    static char texts[2][MOVES_TEXT];
    moves_line line = {.before = *before, .after = *after};
    moves_write(before, texts[0]);
    moves_write(after, texts[1]);
    if (moves_told(texts[0], texts[1])[0] != '\n') return false;
    uint32_t moved = moves_marked(&line);
    uint32_t others = before->count == after->count ? 0 : 1;
    if (moved != moves_fewest(before, after) || screendiff_kit_found.count != moved + others || !moves_turned_is_told(&line)) return false;
    for (uint32_t index = 0; index < screendiff_kit_found.count; index++) {
        if (!moves_line_holds(&line, index)) return false;
    }
    return true;
}

static uint32_t moves_wrong(const moves_order *before, const moves_order *after) {
    if (moves_hold(before, after)) return 0;
    (void)printf("%.*s to %.*s\n", (int)before->count, before->names, (int)after->count, after->names);
    for (uint32_t index = 0; index < screendiff_shown(&screendiff_kit_found); index++) {
        core_str_t words = screendiff_words(&screendiff_kit_found, index);
        (void)printf("  %.*s\n", (int)words.len, words.ptr);
    }
    return 1;
}

static moves_order moves_start(uint32_t count) {
    moves_order order = {.count = count};
    memcpy(order.names, "abcdef", count);
    return order;
}

static bool moves_next(moves_order *order) {
    uint32_t turn = order->count - 1;
    while (turn > 0 && order->names[turn - 1] >= order->names[turn]) turn--;
    if (turn == 0) return false;
    uint32_t other = order->count - 1;
    while (order->names[other] <= order->names[turn - 1]) other--;
    char kept = order->names[turn - 1];
    order->names[turn - 1] = order->names[other];
    order->names[other] = kept;
    for (uint32_t last = order->count - 1; turn < last; turn++, last--) {
        kept = order->names[turn];
        order->names[turn] = order->names[last];
        order->names[last] = kept;
    }
    return true;
}

static uint32_t moves_with_one_more(const moves_order *before, const moves_order *after) {
    uint32_t wrong = 0;
    for (uint32_t place = 0; place <= after->count; place++) {
        moves_order more = *after;
        moves_put(&more, place, 'z');
        wrong += moves_wrong(before, &more);
    }
    return wrong;
}

static uint32_t moves_with_one_less(const moves_order *before, const moves_order *after) {
    uint32_t wrong = 0;
    for (uint32_t place = 0; place < after->count; place++) {
        moves_order less = *after;
        moves_drop(&less, place);
        wrong += moves_wrong(before, &less);
    }
    return wrong;
}

static void t_a_move_under_a_new_block_is_told_by_its_neighbour(ctest_t *test) {
    CHECK_EQ_STR(test, moves_told("{'block':'tonight'},{'block':'keys_now'},{'block':'waits'},{'block':'next_shift'}",
                                  "{'block':'tonight'},{'block':'next_nights'},{'block':'keys_now'},{'block':'next_shift'},{'block':'waits'}"),
                 "\n- \"next nights\" is new on the page, as the second block. (next_nights)\n- \"next shift\" stands before \"waits\" now. (next_shift)");
    CHECK_EQ_U64(test, screendiff_kit_found.entries[1], SCREENDIFF_ADDED);
    CHECK_EQ_U64(test, screendiff_kit_found.entries[3], SCREENDIFF_MOVED);
    CHECK_EQ_U64(test, screendiff_kit_found.entries[4], SCREENDIFF_SAME);
}

static void t_numbers_are_told_only_when_the_move_made_them(ctest_t *test) {
    static const screendiff_kit_case cases[] = {
        {"{'block':'a'},{'block':'b'},{'block':'c'},{'block':'d'}", "{'block':'a'},{'block':'d'},{'block':'b'},{'block':'c'}",
         "\n- \"d\" moves to second place (was fourth). (d)"},
        {"{'block':'a'},{'block':'b'},{'block':'c'}", "{'block':'c'},{'block':'b'}",
         "\n- \"a\" is no longer on the page (was first). (a)\n- \"c\" moves to the top. (c)"},
        {"{'block':'a'},{'block':'b'},{'block':'c'},{'block':'d'}", "{'block':'c'},{'block':'b'},{'block':'d'}",
         "\n- \"a\" is no longer on the page (was first). (a)\n- \"c\" moves to the top. (c)"},
        {"{'block':'a'},{'block':'b'},{'block':'c'},{'block':'d'}", "{'block':'b'},{'block':'c'},{'block':'a'},{'block':'z'},{'block':'d'}",
         "\n- \"a\" moves to third place (was first). (a)\n- \"z\" is new on the page, as the fourth block. (z)"}};
    for (size_t index = 0; index < sizeof cases / sizeof cases[0]; index++) {
        CHECK_EQ_STR(test, moves_told(cases[index].before, cases[index].after), cases[index].told);
    }
}

static void t_a_neighbour_that_stands_twice_is_not_named(ctest_t *test) {
    static const screendiff_kit_case cases[] = {
        {"{'block':'z'},{'block':'x'},{'block':'a'},{'block':'a'},{'block':'c'}",
         "{'block':'n'},{'block':'z'},{'block':'a'},{'block':'a'},{'block':'x'},{'block':'c'}",
         "\n- \"n\" is new on the page, at the top. (n)\n- \"x\" stands further down among the others now. (x)"},
        {"{'block':'z'},{'block':'a'},{'block':'a'},{'block':'x'},{'block':'c'}",
         "{'block':'n'},{'block':'z'},{'block':'x'},{'block':'a'},{'block':'a'},{'block':'c'}",
         "\n- \"n\" is new on the page, at the top. (n)\n- \"x\" stands further up among the others now. (x)"}};
    for (size_t index = 0; index < sizeof cases / sizeof cases[0]; index++) {
        CHECK_EQ_STR(test, moves_told(cases[index].before, cases[index].after), cases[index].told);
    }
}

static void t_every_order_with_one_more_or_one_less_is_told_truly(ctest_t *test) {
    uint32_t orders = 0;
    uint32_t wrong = 0;
    for (uint32_t count = 1; count <= MOVES_MOST; count++) {
        const moves_order before = moves_start(count);
        moves_order after = before;
        do {
            if (orders > 0 && memcmp(before.names, after.names, count) != 0) wrong += moves_wrong(&before, &after);
            wrong += moves_with_one_more(&before, &after) + moves_with_one_less(&before, &after);
            orders++;
        } while (moves_next(&after));
    }
    CHECK_EQ_U64(test, orders, 153);
    CHECK_EQ_U64(test, wrong, 0);
}

CTEST_SUITE("screendiff_moves", {"a_move_under_a_new_block_is_told_by_its_neighbour", t_a_move_under_a_new_block_is_told_by_its_neighbour},
            {"numbers_are_told_only_when_the_move_made_them", t_numbers_are_told_only_when_the_move_made_them},
            {"a_neighbour_that_stands_twice_is_not_named", t_a_neighbour_that_stands_twice_is_not_named},
            {"every_order_with_one_more_or_one_less_is_told_truly", t_every_order_with_one_more_or_one_less_is_told_truly})
