#include "lib/view/layoutwords/src/layoutwords_internal.h"

static const char *const areas[] = {[LAYOUT_SIDE_LEFT] = "at the left",
                                    [LAYOUT_SIDE_RIGHT] = "at the right",
                                    [LAYOUT_SIDE_BOTTOM] = "at the bottom",
                                    [LAYOUT_CENTRE] = "in the middle"};

static const char *const refusals[] = {
    [LAYOUTWORDS_SAME] = "Nothing looks different from before, so there is no new step.",
    [LAYOUTWORDS_STANDARD] =
        "Nothing was changed. This is the standard of everybody. Write your lines as a proposal; an owner accepts it with a press.",
    [LAYOUTWORDS_NOT_YOURS] = "Nothing was changed. This screen belongs to somebody else. You can change only the screen of the person who "
                              "asks; for others write your lines as a proposal.",
    [LAYOUTWORDS_BAD_COUNT] = "Nothing was changed. A change has 1 to 8 lines, this one has ",
    [LAYOUTWORDS_OLD] = "Nothing was changed. The screen is newer than the one you saw.",
    [LAYOUTWORDS_NO_SCREEN] = "Nothing was changed. There is no screen yet.",
    [LAYOUTWORDS_NO_PANEL] = "there is no panel with this name.",
};

static const char *const reasons[] = {
    [LAYOUT_LONG] = "the line or the layout would be too long.",
    [LAYOUT_WORD] = "this is no line of a layout. See the examples of show.",
    [LAYOUT_NAME] = "a name has small letters, digits and _ only.",
    [LAYOUT_SHARE] = "a share is 0 to 1000.",
    [LAYOUT_PANELS] = "a screen has at most 16 panels. Close one first.",
    [LAYOUT_TABS] = "a group has at most 8 panels. Choose another group.",
    [LAYOUT_GROUPS] = "a screen has at most 8 groups. Put it into a group.",
    [LAYOUT_DEPTH] = "the parts would lie too deep inside each other. Choose another place.",
    [LAYOUT_UNKNOWN] = "this panel does not stand on the screen. add brings a closed one.",
    [LAYOUT_THERE] = "this panel stands on the screen already. move moves it.",
    [LAYOUT_LAST] = "the last panel of the middle stays. Add another one there first.",
    [LAYOUT_PLACE] = "there is no such place. Places are counted from 0.",
    [LAYOUT_BAR] = "there is no such bar. Bars are counted from 1 in the order of the text.",
    [LAYOUT_INSIDE] = "a side takes only groups in one direction and no tiles.",
    [LAYOUT_COLUMNS] = "a tile is 1 to 4 columns wide.",
    [LAYOUT_NO_SIDE] = "there is no such side. move cost side left makes one.",
    [LAYOUT_NO_TILE] = "this panel is no tile. tiles cost makes tiles.",
};

enum { REASONS = sizeof reasons / sizeof reasons[0] };

static const char *reason_of(const layoutwords_result *result) {
    uint32_t reason = result->reason;
    if (result->outcome == LAYOUTWORDS_NO_PANEL) return refusals[LAYOUTWORDS_NO_PANEL];
    return reason < REASONS && reasons[reason] != NULL ? reasons[reason] : "this is not possible here.";
}

void layoutwords_put_refusal(core_buf_t *text, layoutwords_rc refusal) {
    layoutwords_put(text, refusals[refusal]);
    layoutwords_put(text, "\n");
}

static void put_count(core_buf_t *text, uint32_t count) {
    layoutwords_put(text, refusals[LAYOUTWORDS_BAD_COUNT]);
    core_buf_put_u64(text, count);
    layoutwords_put(text, ".\n");
}

static void put_line(core_buf_t *text, const layoutwords_result *result) {
    layoutwords_put(text, "Nothing was changed. Line ");
    core_buf_put_u64(text, result->line);
    layoutwords_put(text, " was refused: ");
    layoutwords_put(text, reason_of(result));
    layoutwords_put(text, "\n");
}

static void put_neighbours(core_buf_t *text, const layoutwords_screen *screen, const layout *tree, uint32_t panel) {
    uint32_t count = 0;
    for (uint32_t other = 0; other < tree->panel_count; other++) {
        if (other == panel || tree->panels[other].group != tree->panels[panel].group) continue;
        layoutwords_put(text, count == 0 ? ", beside " : ", ");
        layoutwords_put(text, layoutwords_title(screen, tree->panels[other].name));
        count++;
    }
    if (count == 0) layoutwords_put(text, ", on its own");
}

static void put_moved(core_buf_t *text, const layoutwords_screen *screen, const layout *tree, const layoutwords_moved *moved) {
    layoutwords_put(text, layoutwords_title(screen, moved->name));
    if (moved->what == LAYOUTWORDS_CLOSED) {
        layoutwords_put(text, " is closed.\n");
        return;
    }
    layoutwords_put(text, " now stands ");
    layoutwords_put(text, areas[moved->area]);
    put_neighbours(text, screen, tree, layoutwords_find(tree, moved->name));
    if (moved->area < LAYOUT_CENTRE && tree->sides[moved->area].folded != 0) layoutwords_put(text, "; this side is folded");
    layoutwords_put(text, ".\n");
}

static void put_change(core_buf_t *text, const layoutwords_screen *screen, const layoutwords_result *result, const layout *tree) {
    for (uint32_t index = 0; index < result->count; index++) put_moved(text, screen, tree, &result->moved[index]);
    if (result->count == 0) layoutwords_put(text, "No panel moved. Sizes, sides or open tabs are different now.\n");
    if (result->step) layoutwords_put(text, "The person can undo this with one press.\n");
    layoutwords_put_place(text, screen->history);
}

bool layoutwords_answer(const layoutwords_screen *screen, const layoutwords_result *result, const layoutwords_room *room, core_buf_t *text) {
    bool of_a_line = result->outcome == LAYOUTWORDS_NO_PANEL || result->outcome == LAYOUTWORDS_BAD_LINE;
    if (result->outcome == LAYOUTWORDS_CHANGED) {
        put_change(text, screen, result, &room->after);
    } else if (result->outcome == LAYOUTWORDS_BAD_COUNT) {
        put_count(text, result->line);
    } else if (of_a_line) {
        put_line(text, result);
    } else {
        layoutwords_put_refusal(text, result->outcome);
    }
    if (of_a_line || result->outcome == LAYOUTWORDS_OLD || result->outcome == LAYOUTWORDS_SAME) layoutwords_put_place(text, screen->history);
    if (of_a_line || result->outcome == LAYOUTWORDS_OLD) layoutwords_put_lists(text, screen, &room->before);
    return !core_buf_overflow(text);
}

static void put_noted(core_buf_t *text, const layoutwords_screen *screen, const layoutwords_moved *moved) {
    layoutwords_put(text, layoutwords_title(screen, moved->name));
    layoutwords_put(text, " ");
    layoutwords_put(text, moved->what == LAYOUTWORDS_CLOSED ? "closed" : areas[moved->area]);
}

bool layoutwords_note(const layoutwords_screen *screen, const layoutwords_result *result, core_buf_t *text) {
    if (result->outcome != LAYOUTWORDS_CHANGED) return false;
    layoutwords_put(text, "Changed by an agent: ");
    if (result->count == 0) layoutwords_put(text, "sizes, sides or open tabs");
    for (uint32_t index = 0; index < result->count && index < LAYOUTWORDS_NOTED; index++) {
        if (index > 0) layoutwords_put(text, ", ");
        put_noted(text, screen, &result->moved[index]);
    }
    if (result->count > LAYOUTWORDS_NOTED) {
        layoutwords_put(text, " and ");
        core_buf_put_u64(text, result->count - LAYOUTWORDS_NOTED);
        layoutwords_put(text, " more");
    }
    return !core_buf_overflow(text);
}

bool layoutwords_mark(core_str_t person, core_buf_t *text) {
    if (person.len == 0) return false;
    layoutwords_put(text, "moved by an agent, for ");
    core_buf_put_str(text, person);
    return !core_buf_overflow(text);
}
