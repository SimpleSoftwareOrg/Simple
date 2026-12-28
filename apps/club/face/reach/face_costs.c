#include "apps/club/face/reach/face_costs.h"

#include <string.h>

bool face_costs_shown(const costs_state *costs, bool off) {
    return !off && costs != NULL && costs->book.n_lines > 0;
}

static bool named(const char *name, const char *wanted) {
    return strcmp(name, wanted) == 0;
}

static bool only_with_costs(const char *block) {
    return named(block, "night_left") || named(block, "night_costs") || named(block, "night_tips");
}

static bool moves_to_sold(const char *block) {
    return named(block, "night_bar") || named(block, "night_door");
}

bool face_costs_keeps(const char *page, const char *block, bool shown) {
    if (!named(page, "money_night")) return true;
    return shown ? !moves_to_sold(block) : !only_with_costs(block);
}

const char *face_costs_title(const char *page, const char *block, const char *title, bool shown) {
    return shown && named(page, "money_night") && named(block, "night_money") ? "Came in" : title;
}
